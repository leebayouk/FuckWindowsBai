#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <icmpapi.h>

#include "core/live_inspector.hpp"
#include "core/win_raii.hpp"
#include "core/privilege.hpp"

#include <psapi.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <algorithm>
#include <filesystem>
#include <sstream>
#include <iomanip>
#include <mutex>
#include <unordered_set>

namespace maxopt {

namespace {
void delete_dir_contents_best_effort(const std::filesystem::path& dir, size_t& deleted, unsigned long long& bytes) {
    std::error_code ec;
    if (!std::filesystem::exists(dir, ec) || !std::filesystem::is_directory(dir, ec)) return;
    for (auto it = std::filesystem::recursive_directory_iterator(
             dir, std::filesystem::directory_options::skip_permission_denied, ec);
         !ec && it != std::filesystem::recursive_directory_iterator();
         it.increment(ec)) {
        std::error_code fec;
        if (it->is_symlink(fec) || it.depth() >= 4) { it.disable_recursion_pending(); if (it->is_symlink(fec)) continue; }
        if (!it->is_regular_file(fec)) continue;
        unsigned long long sz = it->file_size(fec);
        if (std::filesystem::remove(it->path(), fec)) {
            ++deleted;
            if (!fec) bytes += sz;
        }
    }
}

bool resolve_ipv4(const std::wstring& host, IN_ADDR& out_addr) {
    if (InetPtonW(AF_INET, host.c_str(), &out_addr) == 1) return true;
    WSADATA wsa{};
    bool wsa_ok = (WSAStartup(MAKEWORD(2, 2), &wsa) == 0);
    ADDRINFOW hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    ADDRINFOW* res = nullptr;
    bool ok = false;
    if (GetAddrInfoW(host.c_str(), nullptr, &hints, &res) == 0 && res) {
        auto* sin = reinterpret_cast<SOCKADDR_IN*>(res->ai_addr);
        out_addr = sin->sin_addr;
        ok = true;
        FreeAddrInfoW(res);
    }
    if (wsa_ok) WSACleanup();
    return ok;
}
} // namespace

namespace {
std::vector<std::filesystem::path> collect_shader_cache_dirs() {
    std::vector<std::filesystem::path> targets;
    wchar_t* local_app = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local_app)) && local_app) {
        std::filesystem::path la(local_app);
        CoTaskMemFree(local_app);
        targets.push_back(la / L"NVIDIA" / L"DXCache");
        targets.push_back(la / L"NVIDIA" / L"GLCache");
        targets.push_back(la / L"NVIDIA Corporation" / L"NV_Cache");
        targets.push_back(la / L"AMD" / L"DxCache");
        targets.push_back(la / L"AMD" / L"GLCache");
        targets.push_back(la / L"D3DSCache");
        targets.push_back(la / L"CrashDumps");
        // PUBG & Unreal Engine crash dumps / stale pipeline caches
        targets.push_back(la / L"TslGame" / L"Saved" / L"Crashes");
        targets.push_back(la / L"TslGame" / L"Saved" / L"Logs");
        targets.push_back(la / L"UnrealEngine" / L"Common" / L"DerivedDataCache");
        targets.push_back(la / L"FortniteGame" / L"Saved" / L"Crashes");
        targets.push_back(la / L"VALORANT" / L"Saved" / L"Crashes");
    }
    wchar_t win_dir[MAX_PATH]{};
    if (GetWindowsDirectoryW(win_dir, MAX_PATH) > 0) {
        targets.push_back(std::filesystem::path(win_dir) / L"Minidump");
    }
    return targets;
}
} // namespace

ShaderCachePreview preview_gpu_shader_caches_and_dumps() {
    ShaderCachePreview out;
    for (const auto& dir : collect_shader_cache_dirs()) {
        std::error_code ec;
        if (!std::filesystem::exists(dir, ec) || !std::filesystem::is_directory(dir, ec)) continue;
        for (auto it = std::filesystem::recursive_directory_iterator(
                 dir, std::filesystem::directory_options::skip_permission_denied, ec);
             !ec && it != std::filesystem::recursive_directory_iterator();
             it.increment(ec)) {
            std::error_code fec;
            if (it->is_symlink(fec) || it.depth() >= 4) { it.disable_recursion_pending(); if (it->is_symlink(fec)) continue; }
            if (!it->is_regular_file(fec)) continue;
            unsigned long long sz = it->file_size(fec);
            if (!fec) {
                ++out.file_count;
                out.total_bytes += sz;
            }
        }
    }
    if (out.file_count == 0) {
        out.summary = L"Shader caches & crash dumps are currently clean (0 MB)";
    } else {
        double mb = static_cast<double>(out.total_bytes) / (1024.0 * 1024.0);
        std::wostringstream ss;
        ss << L"Detected " << out.file_count << L" cache/dump file(s) ("
           << std::fixed << std::setprecision(1) << mb << L" MB ready to clean)";
        out.summary = ss.str();
    }
    return out;
}

ShaderCleanSummary clean_gpu_shader_caches_and_dumps() {
    ShaderCleanSummary out;
    for (const auto& dir : collect_shader_cache_dirs()) {
        delete_dir_contents_best_effort(dir, out.files_deleted, out.bytes_freed);
    }

    unsigned long long mb = out.bytes_freed / (1024ULL * 1024ULL);
    if (out.files_deleted == 0) {
        out.message = L"Shader caches & crash dumps already clean (0 locked/stale files removed)";
    } else {
        out.message = L"Cleaned " + std::to_wstring(out.files_deleted) + L" shader/dump files (" +
                      std::to_wstring(mb) + L" MB freed)";
    }
    return out;
}

std::vector<ProcessInspectItem> scan_top_background_processes(size_t max_items) {
    std::vector<ProcessInspectItem> out;
    const DWORD self_pid = GetCurrentProcessId();

    UniqueHandle snap(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (!snap) return out;
    PROCESSENTRY32W pe{sizeof(pe)};
    if (!Process32FirstW(snap.h, &pe)) return out;

    do {
        if (pe.th32ProcessID == 0 || pe.th32ProcessID == self_pid) continue;
        if (logic::is_protected_process_for_kill(pe.szExeFile)) continue;

        UniqueHandle proc(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, pe.th32ProcessID));
        if (!proc) {
            proc.reset(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID));
        }
        if (!proc) continue;

        PROCESS_MEMORY_COUNTERS_EX pmc{};
        pmc.cb = sizeof(pmc);
        unsigned long long mb = 0;
        if (K32GetProcessMemoryInfo(proc.h, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
            mb = pmc.WorkingSetSize / (1024ULL * 1024ULL);
        }
        if (mb < 8ULL) continue;

        ProcessInspectItem item;
        item.pid = pe.th32ProcessID;
        item.name = pe.szExeFile;
        item.ram_mb = mb;
        item.priority_class = GetPriorityClass(proc.h);
        out.push_back(std::move(item));
    } while (Process32NextW(snap.h, &pe));

    std::sort(out.begin(), out.end(), [](const ProcessInspectItem& a, const ProcessInspectItem& b) {
        if (a.ram_mb != b.ram_mb) return a.ram_mb > b.ram_mb;
        return a.name < b.name;
    });
    if (out.size() > max_items) out.resize(max_items);
    return out;
}

bool lower_background_process_priority(DWORD pid, const std::wstring& exe_name, std::wstring& msg_out) {
    if (pid == 0 || pid == GetCurrentProcessId() || logic::is_protected_process_for_kill(exe_name)) {
        msg_out = L"Blocked: protected system or anti-cheat process";
        return false;
    }
    UniqueHandle proc(OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid));
    if (!proc) {
        msg_out = L"Access denied lowering priority for " + exe_name;
        return false;
    }
    if (!SetPriorityClass(proc.h, BELOW_NORMAL_PRIORITY_CLASS)) {
        msg_out = L"Failed to lower priority for " + exe_name;
        return false;
    }
    msg_out = L"Lowered " + exe_name + L" (PID " + std::to_wstring(pid) + L") to Below Normal";
    return true;
}

bool terminate_background_process(DWORD pid, const std::wstring& exe_name, std::wstring& msg_out) {
    if (pid == 0 || pid == GetCurrentProcessId() || logic::is_protected_process_for_kill(exe_name)) {
        msg_out = L"Blocked: protected system or anti-cheat process";
        return false;
    }
    UniqueHandle proc(OpenProcess(PROCESS_TERMINATE, FALSE, pid));
    if (!proc) {
        msg_out = L"Access denied ending " + exe_name;
        return false;
    }
    if (!TerminateProcess(proc.h, 0)) {
        msg_out = L"Failed to terminate " + exe_name;
        return false;
    }
    msg_out = L"Ended background process " + exe_name + L" (PID " + std::to_wstring(pid) + L")";
    return true;
}

PingMonitorResult run_live_ping_probe(const std::wstring& label, const std::wstring& host, int samples) {
    PingMonitorResult res;
    res.target_label = label.empty() ? host : label;
    res.target_host = host;

    IN_ADDR addr{};
    if (host.empty() || !resolve_ipv4(host, addr)) {
        res.summary_line = res.target_label + L": could not resolve host '" + host + L"'";
        return res;
    }

    struct UniqueIcmp {
        HANDLE h = INVALID_HANDLE_VALUE;
        ~UniqueIcmp() { if (h != INVALID_HANDLE_VALUE) IcmpCloseHandle(h); }
    } icmp_guard{IcmpCreateFile()};
    HANDLE icmp = icmp_guard.h;
    if (icmp == INVALID_HANDLE_VALUE) {
        res.summary_line = res.target_label + L": ICMP unavailable";
        return res;
    }

    char send_data[32] = "FuckWindowsBaiPingProbe";
    BYTE reply_buf[sizeof(ICMP_ECHO_REPLY) + 64]{};
    std::vector<int> rtts;
    int count = std::clamp(samples, 1, 8);
    rtts.reserve(static_cast<size_t>(count));

    for (int i = 0; i < count; ++i) {
        DWORD replies = IcmpSendEcho(icmp, addr.S_un.S_addr, send_data, sizeof(send_data),
                                     nullptr, reply_buf, sizeof(reply_buf), 1200);
        if (replies > 0) {
            auto* rep = reinterpret_cast<PICMP_ECHO_REPLY>(reply_buf);
            if (rep->Status == IP_SUCCESS) {
                rtts.push_back(static_cast<int>(rep->RoundTripTime));
            } else {
                rtts.push_back(-1);
            }
        } else {
            rtts.push_back(-1);
        }
        if (i + 1 < count) Sleep(80);
    }

    res.samples_ms = rtts;
    res.stats = logic::compute_ping_stats(rtts);
    if (res.stats.received == 0) {
        res.summary_line = res.target_label + L" (" + host + L"): 100% packet loss (timeout)";
    } else {
        std::wostringstream ss;
        ss << res.target_label << L" (" << host << L")  |  Avg: " << res.stats.avg_ms << L" ms"
           << L"  |  Min/Max: " << res.stats.min_ms << L"/" << res.stats.max_ms << L" ms"
           << L"  |  Jitter: " << std::fixed << std::setprecision(1) << res.stats.jitter_ms << L" ms"
           << L"  |  Loss: " << res.stats.loss_pct << L"%";
        res.summary_line = ss.str();
    }
    return res;
}

namespace {
std::mutex g_eco_mtx;
std::unordered_set<DWORD> g_eco_throttled_pids;

bool apply_process_ecoqos(HANDLE hproc, bool enable) {
    PROCESS_POWER_THROTTLING_STATE state{};
    state.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
    state.ControlMask = enable ? PROCESS_POWER_THROTTLING_EXECUTION_SPEED : 0;
    state.StateMask   = enable ? PROCESS_POWER_THROTTLING_EXECUTION_SPEED : 0;
    return SetProcessInformation(hproc, ProcessPowerThrottling, &state, sizeof(state)) != FALSE;
}

bool apply_process_high_qos(HANDLE hproc) {
    PROCESS_POWER_THROTTLING_STATE state{};
    state.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
    state.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
    state.StateMask = 0;
    return SetProcessInformation(hproc, ProcessPowerThrottling, &state, sizeof(state)) != FALSE;
}

bool is_pid_still_alive(DWORD pid) {
    UniqueHandle proc(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid));
    if (!proc) return false;
    DWORD code = 0;
    return GetExitCodeProcess(proc.h, &code) && code == STILL_ACTIVE;
}
} // namespace

EcoQosThrottleSummary throttle_background_hogs_ecoqos(const std::wstring& exclude_exe) {
    EcoQosThrottleSummary out;
    const DWORD self_pid = GetCurrentProcessId();
    UniqueHandle snap(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (!snap) {
        out.message = L"Could not enumerate running processes for EcoQoS throttling";
        return out;
    }

    PROCESSENTRY32W pe{sizeof(pe)};
    if (!Process32FirstW(snap.h, &pe)) {
        out.message = L"No processes enumerated";
        return out;
    }

    std::vector<DWORD> newly_throttled;
    do {
        if (pe.th32ProcessID == 0 || pe.th32ProcessID == self_pid) continue;
        if (!logic::is_ecoqos_throttle_target(pe.szExeFile, exclude_exe)) continue;

        UniqueHandle proc(OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID));
        if (!proc) continue;

        bool prio_ok = SetPriorityClass(proc.h, BELOW_NORMAL_PRIORITY_CLASS) != FALSE;
        bool eco_ok  = apply_process_ecoqos(proc.h, true);
        if (prio_ok || eco_ok) {
            newly_throttled.push_back(pe.th32ProcessID);
        }
    } while (Process32NextW(snap.h, &pe));

    {
        std::lock_guard lock(g_eco_mtx);
        for (DWORD pid : newly_throttled) g_eco_throttled_pids.insert(pid);
    }

    out.affected_count = newly_throttled.size();
    if (out.affected_count == 0) {
        out.message = L"No heavy background hogs running (Discord, IDM & anti-cheats spared)";
    } else {
        out.message = L"Throttled " + std::to_wstring(out.affected_count) +
                      L" background hog process(es) to Below Normal + EcoQoS (Discord/IDM/anti-cheats untouched)";
    }
    return out;
}

EcoQosThrottleSummary restore_throttled_processes_ecoqos() {
    EcoQosThrottleSummary out;
    std::vector<DWORD> pids;
    {
        std::lock_guard lock(g_eco_mtx);
        pids.assign(g_eco_throttled_pids.begin(), g_eco_throttled_pids.end());
        g_eco_throttled_pids.clear();
    }

    for (DWORD pid : pids) {
        UniqueHandle proc(OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid));
        if (!proc) continue;
        bool p_ok = SetPriorityClass(proc.h, NORMAL_PRIORITY_CLASS) != FALSE;
        bool e_ok = apply_process_ecoqos(proc.h, false);
        if (p_ok || e_ok) ++out.affected_count;
    }

    if (out.affected_count == 0) {
        out.message = L"All background process priorities are already back to Normal";
    } else {
        out.message = L"Restored " + std::to_wstring(out.affected_count) + L" process(es) to Normal priority & full speed";
    }
    return out;
}

size_t currently_throttled_ecoqos_count() {
    std::lock_guard lock(g_eco_mtx);
    for (auto it = g_eco_throttled_pids.begin(); it != g_eco_throttled_pids.end(); ) {
        if (!is_pid_still_alive(*it)) it = g_eco_throttled_pids.erase(it);
        else ++it;
    }
    return g_eco_throttled_pids.size();
}

long long purge_standby_ram_quick_mb() {
    using FnNtSetSystemInformation = LONG(NTAPI*)(ULONG, PVOID, ULONG);
    enable_privilege(SE_PROF_SINGLE_PROCESS_NAME);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) return 0;
    auto fn = reinterpret_cast<FnNtSetSystemInformation>(GetProcAddress(ntdll, "NtSetSystemInformation"));
    if (!fn) return 0;

    MEMORYSTATUSEX before{sizeof(before)};
    GlobalMemoryStatusEx(&before);
    ULONG cmd = 4; // MemoryPurgeStandbyList
    if (fn(80, &cmd, sizeof(cmd)) < 0) return 0;
    MEMORYSTATUSEX after{sizeof(after)};
    GlobalMemoryStatusEx(&after);
    long long delta = static_cast<long long>(after.ullAvailPhys / (1024ULL * 1024ULL)) -
                      static_cast<long long>(before.ullAvailPhys / (1024ULL * 1024ULL));
    return delta > 0 ? delta : 0;
}

size_t boost_running_game_process(const std::wstring& exe_name) {
    if (exe_name.empty()) return 0;
    UniqueHandle snap(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (!snap) return 0;
    PROCESSENTRY32W pe{sizeof(pe)};
    if (!Process32FirstW(snap.h, &pe)) return 0;
    size_t boosted = 0;
    do {
        if (pe.th32ProcessID == 0 || !logic::iequals_wide(pe.szExeFile, exe_name)) continue;
        UniqueHandle proc(OpenProcess(PROCESS_SET_INFORMATION, FALSE, pe.th32ProcessID));
        if (!proc) continue;
        bool p_ok = SetPriorityClass(proc.h, HIGH_PRIORITY_CLASS) != FALSE;
        bool q_ok = apply_process_high_qos(proc.h);
        if (p_ok || q_ok) ++boosted;
    } while (Process32NextW(snap.h, &pe));
    return boosted;
}

std::vector<std::wstring> query_active_physical_adapter_guids() {
    std::vector<std::wstring> guids;
    ULONG sz = 16384;
    std::vector<BYTE> buf(sz);
    ULONG rc = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST, nullptr,
                                    reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data()), &sz);
    if (rc == ERROR_BUFFER_OVERFLOW) {
        buf.resize(sz);
        rc = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST, nullptr,
                                  reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data()), &sz);
    }
    if (rc != ERROR_SUCCESS) return guids;

    for (auto* cur = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data()); cur; cur = cur->Next) {
        if (cur->OperStatus != IfOperStatusUp) continue;
        if (cur->IfType != IF_TYPE_ETHERNET_CSMACD && cur->IfType != IF_TYPE_IEEE80211) continue;
        if (!cur->AdapterName) continue;
        std::wstring_view desc = cur->Description ? cur->Description : L"";
        std::wstring_view fname = cur->FriendlyName ? cur->FriendlyName : L"";
        if (logic::is_virtual_or_vpn_adapter(desc, fname)) continue;

        std::wstring g = str::utf8_to_wide(cur->AdapterName);
        if (!g.empty()) guids.push_back(std::move(g));
    }
    return guids;
}

} // namespace maxopt
