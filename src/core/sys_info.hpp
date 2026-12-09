#pragma once

#include <string>

namespace maxopt {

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

    // Hardware-aware smart preset flags
    bool has_battery = false;
    bool on_battery = false;
    bool low_ram = false;
    bool has_ssd = true;

    // Live latency & health metrics
    unsigned long timer_cur_100ns = 0;
    unsigned long timer_min_100ns = 0;
    std::wstring power_plan_name;

    std::wstring one_line() const;
    std::wstring health_line(int proc_count) const;
    std::wstring hardware_profile_tag() const;
};

SystemSummary query_system_summary();
void refresh_live_system_metrics(SystemSummary& summary);

} // namespace maxopt
