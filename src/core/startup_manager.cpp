#include "core/startup_manager.hpp"
#include "core/pure_logic.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

#include <array>

namespace maxopt {

namespace {
constexpr const wchar_t* kVisibleServices[] = {
    // Safe non-essential services
    L"DiagTrack", L"dmwappushservice", L"MapsBroker", L"WerSvc",
    L"SysMain", L"WSearch", L"DPS", L"WdiServiceHost", L"WdiSystemHost",
    L"PcaSvc", L"TrkWks", L"lfsvc", L"PhoneSvc", L"SCardSvr",
    L"WalletService", L"WMPNetworkSvc", L"RemoteRegistry", L"TabletInputService",
    L"Spooler", L"bthserv", L"WbioSrvc", L"Fax", L"RetailDemo",
    L"edgeupdate", L"edgeupdatem", L"gupdate", L"gupdatem",
    L"AdobeARMservice", L"MicrosoftEdgeElevationService", L"wisvc",
    // Visible core / anti-cheat / security services (tagged System/AC, skipped by Disable All Safe)
    L"vgc", L"vgk", L"WinDefend", L"SecurityHealthService", L"AudioSrv"
};
} // namespace

bool StartupManager::query_approved_disabled(HKEY root, const wchar_t* approved_subkey, const wchar_t* value_name) {
    BYTE buf[32]{};
    DWORD sz = sizeof(buf);
    DWORD type = 0;
    if (RegGetValueW(root, approved_subkey, value_name, RRF_RT_REG_BINARY, &type, buf, &sz) == ERROR_SUCCESS && sz > 0) {
        return logic::startup_approved_is_disabled(buf, sz);
    }
    return false;
}

LONG StartupManager::write_approved_state(HKEY root, const wchar_t* approved_subkey, const wchar_t* value_name, bool enable) {
    HKEY raw = nullptr;
    LONG rc = RegCreateKeyExW(root, approved_subkey, 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr, &raw, nullptr);
    if (rc != ERROR_SUCCESS) return rc;
    UniqueHKey key(raw);

    std::array<BYTE, 12> data{};
    data[0] = enable ? 0x02 : 0x03;
    if (!enable) {
        FILETIME ft{};
        GetSystemTimeAsFileTime(&ft);
        memcpy(data.data() + 4, &ft, sizeof(ft));
    }
    return RegSetValueExW(key.k, value_name, 0, REG_BINARY, data.data(), static_cast<DWORD>(data.size()));
}

void StartupManager::scan_run_key(HKEY root, const wchar_t* run_subkey, const wchar_t* approved_subkey, const wchar_t* loc_label) {
    HKEY raw = nullptr;
    if (RegOpenKeyExW(root, run_subkey, 0, KEY_QUERY_VALUE, &raw) != ERROR_SUCCESS) return;
    UniqueHKey key(raw);

    for (DWORD i = 0; ; ++i) {
        wchar_t val_name[260]{};
        DWORD name_len = 260;
        BYTE data[1024]{};
        DWORD data_len = sizeof(data);
        DWORD type = 0;

        LONG rc = RegEnumValueW(key.k, i, val_name, &name_len, nullptr, &type, data, &data_len);
        if (rc == ERROR_NO_MORE_ITEMS) break;
        if (rc != ERROR_SUCCESS) continue;
        if (type != REG_SZ && type != REG_EXPAND_SZ) continue;

        std::wstring cmd(reinterpret_cast<const wchar_t*>(data), data_len / sizeof(wchar_t));
        while (!cmd.empty() && cmd.back() == L'\0') cmd.pop_back();
        std::wstring name(val_name, name_len);
        if (name.empty()) continue;

        StartupEntry e;
        e.name = name;
        e.location = loc_label;
        e.detail = cmd;
        e.is_service = false;
        e.is_protected = logic::is_protected_startup_app(name, cmd);
        e.enabled = !query_approved_disabled(root, approved_subkey, name.c_str());
        e.root_hive = root;
        e.approved_subkey = approved_subkey;
        e.value_name = name;
        entries_.push_back(std::move(e));
    }
}

void StartupManager::scan_services() {
    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT));
    if (!scm) return;

    for (const wchar_t* sname : kVisibleServices) {
        UniqueScHandle svc(OpenServiceW(scm.h, sname, SERVICE_QUERY_CONFIG));
        if (!svc) continue;

        DWORD needed = 0;
        QueryServiceConfigW(svc.h, nullptr, 0, &needed);
        if (needed == 0) continue;
        std::vector<BYTE> buf(needed);
        auto* cfg = reinterpret_cast<QUERY_SERVICE_CONFIGW*>(buf.data());
        if (!QueryServiceConfigW(svc.h, cfg, needed, &needed)) continue;

        StartupEntry e;
        e.name = (cfg->lpDisplayName && cfg->lpDisplayName[0]) ? cfg->lpDisplayName : sname;
        e.location = L"Service";
        e.detail = std::wstring(L"Service: ") + sname + L" (" +
                   (cfg->dwStartType == SERVICE_AUTO_START ? L"Automatic" :
                    cfg->dwStartType == SERVICE_DEMAND_START ? L"Manual" : L"Disabled") + L")";
        e.is_service = true;
        e.is_protected = !logic::is_safe_startup_service(sname);
        e.enabled = (cfg->dwStartType != SERVICE_DISABLED);
        e.service_name = sname;
        e.orig_start_type = (cfg->dwStartType == SERVICE_DISABLED) ? SERVICE_DEMAND_START : cfg->dwStartType;
        entries_.push_back(std::move(e));
    }
}

void StartupManager::scan() {
    entries_.clear();
    scan_run_key(
        HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run",
        L"HKCU Run");
    scan_run_key(
        HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run",
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run",
        L"HKLM Run");
    scan_run_key(
        HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Run",
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run32",
        L"HKLM Run32");
    scan_services();

    for (size_t i = 0; i < entries_.size(); ++i) {
        entries_[i].index = i;
    }
}

bool StartupManager::set_enabled(size_t index, bool enable, SnapshotManager& snap, std::wstring& msg_out) {
    if (index >= entries_.size()) {
        msg_out = L"Invalid startup entry index";
        return false;
    }
    auto& e = entries_[index];

    if (!e.is_service) {
        LONG rc = write_approved_state(e.root_hive, e.approved_subkey.c_str(), e.value_name.c_str(), enable);
        if (rc != ERROR_SUCCESS) {
            msg_out = L"Failed to update StartupApproved: " + reg::format_win32_error(static_cast<DWORD>(rc));
            return false;
        }
        e.enabled = enable;
        msg_out = (enable ? L"Enabled startup app: " : L"Disabled startup app: ") + e.name;
        return true;
    }

    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT));
    if (!scm) {
        msg_out = L"OpenSCManagerW failed: " + reg::format_win32_error(GetLastError());
        return false;
    }

    if (!enable) {
        snap.record_service(e.service_name, e.orig_start_type);
        UniqueScHandle svc(OpenServiceW(scm.h, e.service_name.c_str(), SERVICE_CHANGE_CONFIG | SERVICE_STOP));
        if (svc) {
            SERVICE_STATUS st{};
            ControlService(svc.h, SERVICE_CONTROL_STOP, &st);
        } else {
            svc.reset(OpenServiceW(scm.h, e.service_name.c_str(), SERVICE_CHANGE_CONFIG));
            if (!svc) {
                msg_out = L"Cannot modify service " + e.service_name + L": " + reg::format_win32_error(GetLastError());
                return false;
            }
        }
        if (!ChangeServiceConfigW(svc.h, SERVICE_NO_CHANGE, SERVICE_DISABLED, SERVICE_NO_CHANGE,
                                  nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr)) {
            msg_out = L"ChangeServiceConfigW failed: " + reg::format_win32_error(GetLastError());
            return false;
        }
        e.enabled = false;
        e.detail = L"Service: " + e.service_name + L" (Disabled)";
        msg_out = L"Disabled startup service: " + e.service_name;
        return true;
    } else {
        DWORD target = snap.find_service_start(e.service_name).value_or(e.orig_start_type);
        if (target == SERVICE_DISABLED) target = SERVICE_DEMAND_START;
        UniqueScHandle svc(OpenServiceW(scm.h, e.service_name.c_str(), SERVICE_CHANGE_CONFIG));
        if (!svc) {
            msg_out = L"Cannot modify service " + e.service_name + L": " + reg::format_win32_error(GetLastError());
            return false;
        }
        if (!ChangeServiceConfigW(svc.h, SERVICE_NO_CHANGE, target, SERVICE_NO_CHANGE,
                                  nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr)) {
            msg_out = L"ChangeServiceConfigW failed: " + reg::format_win32_error(GetLastError());
            return false;
        }
        e.enabled = true;
        e.detail = L"Service: " + e.service_name + L" (" + (target == SERVICE_AUTO_START ? L"Automatic" : L"Manual") + L")";
        msg_out = L"Re-enabled startup service: " + e.service_name;
        return true;
    }
}

size_t StartupManager::set_all(bool enable, SnapshotManager& snap, std::wstring& msg_out) {
    size_t changed = 0;
    size_t skipped = 0;
    std::wstring tmp;
    for (size_t i = 0; i < entries_.size(); ++i) {
        if (!enable && entries_[i].is_protected) {
            ++skipped;
            continue;
        }
        if (entries_[i].enabled == enable) continue;
        if (set_enabled(i, enable, snap, tmp)) ++changed;
    }
    if (!enable) {
        msg_out = L"Disabled " + std::to_wstring(changed) + L" safe startup item(s) (" +
                  std::to_wstring(skipped) + L" System/AC item(s) kept intact)";
    } else {
        msg_out = L"Re-enabled " + std::to_wstring(changed) + L" startup item(s)";
    }
    return changed;
}

} // namespace maxopt
