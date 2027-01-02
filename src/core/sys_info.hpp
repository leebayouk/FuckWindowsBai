#pragma once
#include "core/pure_logic.hpp"

#include <string>
#include <vector>

namespace maxopt {

struct MonitorRefreshInfo {
    std::wstring device_name;
    unsigned int width = 0;
    unsigned int height = 0;
    unsigned int current_hz = 0;
    unsigned int max_hz = 0;

    bool needs_fix() const { return max_hz > current_hz && current_hz > 0; }
};

struct GameDriveHealth {
    std::wstring drive_root;
    unsigned long long free_gb = 0;
    unsigned long long total_gb = 0;
    int free_pct = 100;
    bool is_ssd = true;

    bool has_warning() const { return !is_ssd || free_pct < 15; }
};

struct AntiCheatStatus {
    bool has_vanguard = false;
    bool has_faceit = false;
    bool has_eac = false;
    bool has_battleye = false;

    bool any() const { return has_vanguard || has_faceit || has_eac || has_battleye; }
    std::wstring summary_line() const;
};

struct SystemSummary {
    std::wstring cpu_name;
    std::wstring gpu_name;
    std::wstring os_version;
    unsigned long long ram_total_mb = 0;
    unsigned long long ram_used_mb = 0;
    unsigned long long ram_avail_mb = 0;
    unsigned int ram_load_pct = 0;
    unsigned int logical_cpus = 0;
    bool has_nvidia_gpu = false;
    bool has_amd_gpu = false;

    bool has_battery = false;
    bool on_battery = false;
    bool low_ram = false;
    bool has_ssd = true;

    unsigned long timer_cur_100ns = 0;
    unsigned long timer_min_100ns = 0;
    std::wstring power_plan_name;

    MonitorRefreshInfo monitor;
    AntiCheatStatus anti_cheat;
    std::vector<GameDriveHealth> game_drives;
    logic::SmbiosRamInfo ram_hw;
    bool vbs_hvci_enabled = false;

    std::wstring one_line() const;
    std::wstring health_line(int proc_count) const;
    std::wstring hardware_profile_tag() const;
};

SystemSummary query_system_summary();
void refresh_live_system_metrics(SystemSummary& summary);
MonitorRefreshInfo detect_primary_monitor_refresh();
bool apply_primary_monitor_max_refresh(std::wstring& msg_out);
AntiCheatStatus detect_installed_anti_cheats();
std::vector<GameDriveHealth> scan_game_drives();

} // namespace maxopt
