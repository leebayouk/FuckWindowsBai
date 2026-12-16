#pragma once

#include <windows.h>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace maxopt {

struct RegBackupEntry {
    std::wstring hive;
    std::wstring subkey;
    std::wstring value_name;
    bool existed = false;
    std::wstring type;
    DWORD dword_val = 0;
    std::wstring str_val;
    std::vector<BYTE> bin_val;
};

struct ServiceBackupEntry {
    std::wstring service_name;
    DWORD start_type = SERVICE_DEMAND_START;
};

class SnapshotManager {
public:
    SnapshotManager();

    bool create_restore_point(const std::wstring& description, std::wstring& status_out);
    void record_reg_dword(HKEY root, const wchar_t* subkey, const wchar_t* value);
    void record_reg_string(HKEY root, const wchar_t* subkey, const wchar_t* value);
    void record_reg_binary(HKEY root, const wchar_t* subkey, const wchar_t* value);
    void record_service(const std::wstring& service_name, DWORD original_start_type);
    void record_power_scheme(const std::wstring& guid_str);

    std::optional<RegBackupEntry> find_reg(HKEY root, const wchar_t* subkey, const wchar_t* value) const;
    std::optional<DWORD> find_service_start(const std::wstring& service_name) const;
    std::optional<std::wstring> original_power_scheme() const { return orig_power_guid_; }

    bool save_to_disk(std::wstring& path_out);
    bool load_latest();
    bool has_snapshot() const { return !reg_entries_.empty() || !svc_entries_.empty() || orig_power_guid_.has_value(); }
    std::wstring snapshot_dir() const { return dir_.wstring(); }

private:
    static std::wstring hive_name(HKEY root);
    static std::string wide_to_utf8(const std::wstring& w);
    static std::wstring utf8_to_wide(const std::string& s);
    static std::string json_escape(const std::string& s);

    std::filesystem::path dir_;
    std::vector<RegBackupEntry> reg_entries_;
    std::vector<ServiceBackupEntry> svc_entries_;
    std::optional<std::wstring> orig_power_guid_;
};

} // namespace maxopt
