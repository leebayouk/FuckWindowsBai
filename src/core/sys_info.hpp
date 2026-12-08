#pragma once

#include <string>

namespace maxopt {

struct SystemSummary {
    std::wstring cpu_name;
    std::wstring gpu_name;
    std::wstring os_version;
    unsigned long long ram_total_mb = 0;
    unsigned long long ram_used_mb = 0;
    unsigned int ram_load_pct = 0;
    unsigned int logical_cpus = 0;
    bool has_nvidia_gpu = false;
    bool has_amd_gpu = false;

    std::wstring one_line() const;
};

SystemSummary query_system_summary();

} // namespace maxopt
