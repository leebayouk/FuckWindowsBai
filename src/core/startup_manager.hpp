#pragma once

#include <windows.h>
#include <string>
#include <vector>

namespace maxopt {

class SnapshotManager;

struct StartupEntry {
    size_t index = 0;
    std::wstring name;
    std::wstring location;        // "HKCU Run", "HKLM Run", "HKLM Run32", or "Service"
    std::wstring detail;          // Command line or service display name
    bool is_service = false;
    bool is_protected = false;    // System, driver, anti-cheat, or FuckWindowsBai itself
    bool enabled = true;

    // Backing targets for non-destructive toggling
    HKEY root_hive = nullptr;
    std::wstring approved_subkey;
    std::wstring value_name;
    std::wstring service_name;
    DWORD orig_start_type = SERVICE_AUTO_START;
};

class StartupManager {
public:
    void scan();
    std::vector<StartupEntry> entries() const { return entries_; }
    size_t count() const { return entries_.size(); }

    bool set_enabled(size_t index, bool enable, SnapshotManager& snap, std::wstring& msg_out);
    size_t set_all(bool enable, SnapshotManager& snap, std::wstring& msg_out);

private:
    void scan_run_key(HKEY root, const wchar_t* run_subkey, const wchar_t* approved_subkey, const wchar_t* loc_label);
    void scan_services();
    static bool query_approved_disabled(HKEY root, const wchar_t* approved_subkey, const wchar_t* value_name);
    static LONG write_approved_state(HKEY root, const wchar_t* approved_subkey, const wchar_t* value_name, bool enable);

    std::vector<StartupEntry> entries_;
};

} // namespace maxopt
