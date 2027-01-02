#pragma once

#include "core/pure_logic.hpp"

#include <windows.h>
#include <string>
#include <vector>

namespace maxopt {

struct ProcessInspectItem {
    DWORD pid = 0;
    std::wstring name;
    unsigned long long ram_mb = 0;
    DWORD priority_class = NORMAL_PRIORITY_CLASS;
};

struct ShaderCleanSummary {
    size_t files_deleted = 0;
    unsigned long long bytes_freed = 0;
    std::wstring message;
};

struct PingMonitorResult {
    std::wstring target_label;
    std::wstring target_host;
    logic::PingStats stats;
    std::vector<int> samples_ms;
    std::wstring summary_line;
};

struct ShaderCachePreview {
    size_t file_count = 0;
    unsigned long long total_bytes = 0;
    std::wstring summary;
};

ShaderCachePreview preview_gpu_shader_caches_and_dumps();
ShaderCleanSummary clean_gpu_shader_caches_and_dumps();
std::vector<ProcessInspectItem> scan_top_background_processes(size_t max_items = 15);
bool lower_background_process_priority(DWORD pid, const std::wstring& exe_name, std::wstring& msg_out);
bool terminate_background_process(DWORD pid, const std::wstring& exe_name, std::wstring& msg_out);
PingMonitorResult run_live_ping_probe(const std::wstring& label, const std::wstring& host, int samples = 4);

struct EcoQosThrottleSummary {
    size_t affected_count = 0;
    std::wstring message;
};

EcoQosThrottleSummary throttle_background_hogs_ecoqos(const std::wstring& exclude_exe = L"");
EcoQosThrottleSummary restore_throttled_processes_ecoqos();
size_t currently_throttled_ecoqos_count();
long long purge_standby_ram_quick_mb();
size_t boost_running_game_process(const std::wstring& exe_name);
std::vector<std::wstring> query_active_physical_adapter_guids();

} // namespace maxopt
