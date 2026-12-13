#include "tweaks/process_strip_tweak.hpp"
#include "core/pure_logic.hpp"
#include "core/service_util.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

#include <vector>

namespace maxopt {

namespace {
constexpr const wchar_t* kPerUserTemplates[] = {
    L"OneSyncSvc", L"UserDataSvc", L"UnistoreSvc",
    L"PimIndexMaintenanceSvc", L"BcastDVRUserService",
    L"PrintWorkflowUserSvc", L"MessagingService", L"PenService"
};

constexpr const wchar_t* kExtraIdleServices[] = {
    L"DusmSvc", L"SSDPSRV", L"upnphost", L"FDResPub", L"fdPHost",
    L"StiSvc", L"SensorService", L"SensrSvc", L"SensorDataService",
    L"CscService", L"fhsvc", L"WpcMonSvc", L"AJRouter", L"icssvc",
    L"vmickvpexchange", L"vmicguestinterface", L"vmicshutdown",
    L"vmicheartbeat", L"vmicrdv", L"vmictimesync", L"vmicvss"
};

struct PrelaunchRule {
    HKEY root;
    const wchar_t* subkey;
    const wchar_t* value;
    DWORD target;
};

const PrelaunchRule kPrelaunchRules[] = {
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\WindowsRuntime\\ActivatableClassId\\Windows.Gaming.GameBar.PresenceServer.Internal.PresenceWriter", L"ActivationType", 0},
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\MicrosoftEdge\\Main", L"AllowPrelaunch", 0},
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\MicrosoftEdge\\TabPreloader", L"AllowTabPreloading", 0},
    {HKEY_CURRENT_USER,  L"Software\\Microsoft\\TabletTip\\1.7", L"EnableDesktopModeAutoInvoke", 0}
};

std::vector<std::wstring> collect_matching_per_user_instances(SC_HANDLE scm) {
    std::vector<std::wstring> found;
    DWORD needed = 0, count = 0, resume = 0;
    EnumServicesStatusExW(scm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_STATE_ALL,
                          nullptr, 0, &needed, &count, &resume, nullptr);
    if (needed == 0) return found;
    std::vector<BYTE> buf(needed);
    if (!EnumServicesStatusExW(scm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_STATE_ALL,
                               buf.data(), needed, &needed, &count, &resume, nullptr)) {
        return found;
    }
    auto* list = reinterpret_cast<ENUM_SERVICE_STATUS_PROCESSW*>(buf.data());
    for (DWORD i = 0; i < count; ++i) {
        std::wstring sname = list[i].lpServiceName ? list[i].lpServiceName : L"";
        if (sname.empty() || logic::is_protected_service_name(sname)) continue;
        for (const wchar_t* base : kPerUserTemplates) {
            if (logic::matches_per_user_service_instance(sname, base)) {
                found.push_back(sname);
                break;
            }
        }
    }
    return found;
}

std::optional<DWORD> read_svc_start(const wchar_t* sname) {
    std::wstring key = std::wstring(L"SYSTEM\\CurrentControlSet\\Services\\") + sname;
    return reg::read_dword(HKEY_LOCAL_MACHINE, key.c_str(), L"Start");
}

bool disable_svc_smart(SC_HANDLE, const wchar_t* sname, SnapshotManager& snap) {
    if (logic::is_protected_service_name(sname)) return false;
    auto orig = service_util::query_service_start_type(sname);
    if (!orig) return false;
    snap.record_service(sname, *orig);
    return service_util::set_service_start_type(sname, SERVICE_DISABLED, true).ok;
}
} // namespace

TweakState CustomOsProcessStripTweak::inspect(std::wstring& detail_out) {
    size_t present = 0, disabled = 0;
    for (const wchar_t* s : kPerUserTemplates) {
        auto v = read_svc_start(s);
        if (!v) continue;
        ++present;
        if (*v == SERVICE_DISABLED) ++disabled;
    }
    for (const wchar_t* s : kExtraIdleServices) {
        auto v = read_svc_start(s);
        if (!v) continue;
        ++present;
        if (*v == SERVICE_DISABLED) ++disabled;
    }

    detail_out = std::to_wstring(disabled) + L"/" + std::to_wstring(present) + L" per-user & idle daemon services disabled";
    if (present == 0 || disabled == present) return TweakState::Applied;
    if (disabled > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult CustomOsProcessStripTweak::apply(SnapshotManager& snap) {
    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT | SC_MANAGER_ENUMERATE_SERVICE));
    size_t changed = 0;

    for (const wchar_t* s : kPerUserTemplates) {
        if (disable_svc_smart(scm.h, s, snap)) ++changed;
    }
    if (scm) {
        for (const auto& inst : collect_matching_per_user_instances(scm.h)) {
            if (disable_svc_smart(scm.h, inst.c_str(), snap)) ++changed;
        }
    }
    for (const wchar_t* s : kExtraIdleServices) {
        if (disable_svc_smart(scm.h, s, snap)) ++changed;
    }

    for (const auto& r : kPrelaunchRules) {
        snap.record_reg_dword(r.root, r.subkey, r.value);
        reg::write_dword(r.root, r.subkey, r.value, r.target);
    }

    return {changed > 0, true, L"Stripped " + std::to_wstring(changed) + L" per-user/idle service hosts & prelaunch hooks (reboot for full process drop)"};
}

TweakResult CustomOsProcessStripTweak::revert(SnapshotManager& snap) {
    auto restore_svc = [&](const wchar_t* s) {
        if (!service_util::query_service_start_type(s).has_value()) return;
        DWORD target = snap.find_service_start(s).value_or(SERVICE_DEMAND_START);
        if (target == SERVICE_DISABLED) target = SERVICE_DEMAND_START;
        service_util::set_service_start_type(s, target, false);
    };

    for (const wchar_t* s : kPerUserTemplates) restore_svc(s);
    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT | SC_MANAGER_ENUMERATE_SERVICE));
    if (scm) {
        for (const auto& inst : collect_matching_per_user_instances(scm.h)) {
            restore_svc(inst.c_str());
        }
    }
    for (const wchar_t* s : kExtraIdleServices) restore_svc(s);
    for (const auto& r : kPrelaunchRules) {
        auto rec = snap.find_reg(r.root, r.subkey, r.value);
        if (rec && rec->existed) reg::write_dword(r.root, r.subkey, r.value, rec->dword_val);
        else reg::delete_value(r.root, r.subkey, r.value);
    }
    return {true, true, L"Restored per-user service templates, idle daemons & prelaunch defaults (reboot required)"};
}

} // namespace maxopt
