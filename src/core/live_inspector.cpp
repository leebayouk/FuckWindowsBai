#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <icmpapi.h>

#include "core/live_inspector.hpp"
#include "core/win_raii.hpp"

#include <psapi.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <algorithm>
#include <filesystem>
#include <sstream>
#include <iomanip>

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

    HANDLE icmp = IcmpCreateFile();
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
    IcmpCloseHandle(icmp);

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

} // namespace maxopt
