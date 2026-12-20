#include "core/snapshot.hpp"
#include "core/pure_logic.hpp"
#include "core/win_raii.hpp"

#include <shlobj.h>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>

namespace maxopt {

namespace {
#pragma pack(push, 1)
struct RestorePtInfoW {
    DWORD dwEventType;
    DWORD dwRestorePtType;
    INT64 llSequenceNumber;
    WCHAR szDescription[256];
};
struct StateMgrStatus {
    DWORD nStatus;
    INT64 llSequenceNumber;
};
#pragma pack(pop)

using FnSRSetRestorePointW = BOOL(WINAPI*)(RestorePtInfoW*, StateMgrStatus*);
} // namespace

SnapshotManager::SnapshotManager() {
    wchar_t* prog_data = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_ProgramData, 0, nullptr, &prog_data)) && prog_data) {
        dir_ = std::filesystem::path(prog_data) / L"FuckWindowsBai" / L"snapshots";
        CoTaskMemFree(prog_data);
    } else {
        dir_ = std::filesystem::current_path() / L"snapshots";
    }
    std::error_code ec;
    std::filesystem::create_directories(dir_, ec);
    load_latest();
}

bool SnapshotManager::create_restore_point(const std::wstring& description, std::wstring& status_out) {
    HMODULE mod = LoadLibraryW(L"srclient.dll");
    if (!mod) {
        status_out = L"srclient.dll unavailable; JSON snapshot still active";
        return false;
    }
    auto fn = reinterpret_cast<FnSRSetRestorePointW>(GetProcAddress(mod, "SRSetRestorePointW"));
    if (!fn) {
        FreeLibrary(mod);
        status_out = L"SRSetRestorePointW missing; JSON snapshot still active";
        return false;
    }

    RestorePtInfoW info{};
    info.dwEventType = 100;
    info.dwRestorePtType = 10;
    wcsncpy_s(info.szDescription, description.c_str(), _TRUNCATE);

    StateMgrStatus st{};
    BOOL ok = fn(&info, &st);
    FreeLibrary(mod);

    if (ok) {
        status_out = L"Windows Restore Point created (seq " + std::to_wstring(st.llSequenceNumber) + L")";
        return true;
    }
    status_out = L"Restore Point skipped (" + reg::format_win32_error(st.nStatus) + L"); JSON backup saved";
    return false;
}

std::wstring SnapshotManager::hive_name(HKEY root) {
    return (root == HKEY_CURRENT_USER) ? L"HKCU" : L"HKLM";
}

void SnapshotManager::record_reg_dword(HKEY root, const wchar_t* subkey, const wchar_t* value) {
    if (find_reg(root, subkey, value).has_value()) return;
    RegBackupEntry e;
    e.hive = hive_name(root);
    e.subkey = subkey;
    e.value_name = value;
    e.type = L"DWORD";
    auto cur = reg::read_dword(root, subkey, value);
    if (cur.has_value()) {
        e.existed = true;
        e.dword_val = *cur;
    }
    reg_entries_.push_back(std::move(e));
}

void SnapshotManager::record_reg_string(HKEY root, const wchar_t* subkey, const wchar_t* value) {
    if (find_reg(root, subkey, value).has_value()) return;
    RegBackupEntry e;
    e.hive = hive_name(root);
    e.subkey = subkey;
    e.value_name = value;
    e.type = L"SZ";
    auto cur = reg::read_string(root, subkey, value);
    if (cur.has_value()) {
        e.existed = true;
        e.str_val = *cur;
    }
    reg_entries_.push_back(std::move(e));
}

void SnapshotManager::record_reg_binary(HKEY root, const wchar_t* subkey, const wchar_t* value) {
    if (find_reg(root, subkey, value).has_value()) return;
    RegBackupEntry e;
    e.hive = hive_name(root);
    e.subkey = subkey;
    e.value_name = value;
    e.type = L"BIN";
    auto cur = reg::read_binary(root, subkey, value);
    if (cur.has_value()) {
        e.existed = true;
        e.bin_val = std::move(*cur);
    }
    reg_entries_.push_back(std::move(e));
}

void SnapshotManager::record_service(const std::wstring& service_name, DWORD original_start_type) {
    if (find_service_start(service_name).has_value()) return;
    svc_entries_.push_back({service_name, original_start_type});
}

void SnapshotManager::record_power_scheme(const std::wstring& guid_str) {
    if (!orig_power_guid_.has_value()) {
        orig_power_guid_ = guid_str;
    }
}

std::optional<RegBackupEntry> SnapshotManager::find_reg(HKEY root, const wchar_t* subkey, const wchar_t* value) const {
    const auto h = hive_name(root);
    for (const auto& e : reg_entries_) {
        if (e.hive == h && _wcsicmp(e.subkey.c_str(), subkey) == 0 && _wcsicmp(e.value_name.c_str(), value) == 0) {
            return e;
        }
    }
    return std::nullopt;
}

std::optional<DWORD> SnapshotManager::find_service_start(const std::wstring& service_name) const {
    for (const auto& s : svc_entries_) {
        if (_wcsicmp(s.service_name.c_str(), service_name.c_str()) == 0) return s.start_type;
    }
    return std::nullopt;
}

std::string SnapshotManager::wide_to_utf8(const std::wstring& w) {
    if (w.empty()) return {};
    int sz = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (sz <= 0) return {};
    std::string out(static_cast<size_t>(sz), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), sz, nullptr, nullptr);
    return out;
}

std::wstring SnapshotManager::utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    int sz = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (sz <= 0) return {};
    std::wstring out(static_cast<size_t>(sz), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), sz);
    return out;
}

std::string SnapshotManager::json_escape(const std::string& s) {
    return logic::json_escape(s);
}

bool SnapshotManager::save_to_disk(std::wstring& path_out) {
    auto now = std::chrono::system_clock::now().time_since_epoch();
    auto secs = std::chrono::duration_cast<std::chrono::seconds>(now).count();
    auto file = dir_ / (L"snapshot_" + std::to_wstring(secs) + L".json");
    auto latest = dir_ / L"latest.dat";
    auto latest_tmp = dir_ / L"latest.dat.tmp";

    std::ofstream jf(file, std::ios::binary | std::ios::trunc);
    if (!jf) return false;

    jf << "{\n";
    jf << "  \"power_scheme\": \"" << (orig_power_guid_ ? json_escape(wide_to_utf8(*orig_power_guid_)) : "") << "\",\n";
    jf << "  \"registry\": [\n";
    for (size_t i = 0; i < reg_entries_.size(); ++i) {
        const auto& r = reg_entries_[i];
        jf << "    {\"hive\":\"" << json_escape(wide_to_utf8(r.hive))
           << "\",\"subkey\":\"" << json_escape(wide_to_utf8(r.subkey))
           << "\",\"name\":\"" << json_escape(wide_to_utf8(r.value_name))
           << "\",\"existed\":" << (r.existed ? "true" : "false")
           << ",\"type\":\"" << json_escape(wide_to_utf8(r.type))
           << "\",\"dword\":" << r.dword_val
           << ",\"str\":\"" << json_escape(r.type == L"BIN" ? logic::bytes_to_hex(r.bin_val) : wide_to_utf8(r.str_val)) << "\"}"
           << (i + 1 < reg_entries_.size() ? "," : "") << "\n";
    }
    jf << "  ],\n  \"services\": [\n";
    for (size_t i = 0; i < svc_entries_.size(); ++i) {
        const auto& s = svc_entries_[i];
        jf << "    {\"name\":\"" << json_escape(wide_to_utf8(s.service_name))
           << "\",\"start\":" << s.start_type << "}"
           << (i + 1 < svc_entries_.size() ? "," : "") << "\n";
    }
    jf << "  ]\n}\n";
    jf.close();

    {
        std::ofstream lf(latest_tmp, std::ios::binary | std::ios::trunc);
        if (lf) {
            if (orig_power_guid_) lf << "P\t" << logic::tsv_escape(wide_to_utf8(*orig_power_guid_)) << "\n";
            for (const auto& r : reg_entries_) {
                lf << "R\t" << logic::tsv_escape(wide_to_utf8(r.hive))
                   << "\t" << logic::tsv_escape(wide_to_utf8(r.subkey))
                   << "\t" << logic::tsv_escape(wide_to_utf8(r.value_name))
                   << "\t" << (r.existed ? 1 : 0)
                   << "\t" << logic::tsv_escape(wide_to_utf8(r.type))
                   << "\t" << r.dword_val
                   << "\t" << logic::tsv_escape(r.type == L"BIN" ? logic::bytes_to_hex(r.bin_val) : wide_to_utf8(r.str_val)) << "\n";
            }
            for (const auto& s : svc_entries_) {
                lf << "S\t" << logic::tsv_escape(wide_to_utf8(s.service_name)) << "\t" << s.start_type << "\n";
            }
            lf.flush();
            if (lf.good()) {
                lf.close();
                MoveFileExW(latest_tmp.c_str(), latest.c_str(), MOVEFILE_REPLACE_EXISTING);
            }
        }
    }

    // Rotate old snapshot_*.json backups, retaining the 10 newest files
    {
        std::error_code ec;
        std::vector<std::filesystem::path> snaps;
        for (const auto& ent : std::filesystem::directory_iterator(dir_, ec)) {
            if (ec) break;
            std::wstring fn = ent.path().filename().wstring();
            if (fn.rfind(L"snapshot_", 0) == 0 && ent.path().extension() == L".json") {
                snaps.push_back(ent.path());
            }
        }
        if (snaps.size() > 10) {
            std::sort(snaps.begin(), snaps.end());
            for (size_t i = 0; i + 10 < snaps.size(); ++i) {
                std::error_code rec;
                std::filesystem::remove(snaps[i], rec);
            }
        }
    }

    path_out = file.wstring();
    return true;
}

bool SnapshotManager::load_latest() {
    auto latest = dir_ / L"latest.dat";
    std::ifstream lf(latest, std::ios::binary);
    if (!lf) return false;

    reg_entries_.clear();
    svc_entries_.clear();
    orig_power_guid_.reset();

    std::string line;
    while (std::getline(lf, line)) {
        auto parts = logic::split_tsv_line(line);
        if (parts.empty()) continue;
        try {
            if (parts[0] == "P" && parts.size() >= 2 && !parts[1].empty()) {
                orig_power_guid_ = utf8_to_wide(parts[1]);
            } else if (parts[0] == "R" && parts.size() >= 8) {
                RegBackupEntry e;
                e.hive = utf8_to_wide(parts[1]);
                e.subkey = utf8_to_wide(parts[2]);
                e.value_name = utf8_to_wide(parts[3]);
                e.existed = (parts[4] == "1");
                e.type = utf8_to_wide(parts[5]);
                e.dword_val = static_cast<DWORD>(std::stoul(parts[6]));
                if (e.type == L"BIN") {
                    e.bin_val = logic::hex_to_bytes(parts[7]);
                } else {
                    e.str_val = utf8_to_wide(parts[7]);
                }
                reg_entries_.push_back(std::move(e));
            } else if (parts[0] == "S" && parts.size() >= 3) {
                svc_entries_.push_back({utf8_to_wide(parts[1]), static_cast<DWORD>(std::stoul(parts[2]))});
            }
        } catch (...) {
            continue;
        }
    }
    return has_snapshot();
}

} // namespace maxopt
