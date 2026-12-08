#include "core/sys_info.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
std::wstring trim_wide(std::wstring s) {
    while (!s.empty() && (s.front() == L' ' || s.front() == L'\t')) s.erase(s.begin());
    while (!s.empty() && (s.back() == L' ' || s.back() == L'\t')) s.pop_back();
    return s;
}

std::wstring query_primary_gpu() {
    constexpr wchar_t kDispRoot[] =
        L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}";
    HKEY raw = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kDispRoot, 0, KEY_ENUMERATE_SUB_KEYS, &raw) != ERROR_SUCCESS) {
        return L"Unknown GPU";
    }
    UniqueHKey root(raw);

    std::wstring fallback;
    wchar_t sub[64]{};
    for (DWORD i = 0; ; ++i) {
        DWORD len = 64;
        if (RegEnumKeyExW(root.k, i, sub, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        if (len != 4 || sub[0] < L'0' || sub[0] > L'9') continue;
        std::wstring full = std::wstring(kDispRoot) + L"\\" + sub;
        auto desc = reg::read_string(HKEY_LOCAL_MACHINE, full.c_str(), L"DriverDesc");
        if (!desc || desc->empty()) continue;
        auto prov = reg::read_string(HKEY_LOCAL_MACHINE, full.c_str(), L"ProviderName").value_or(L"");
        if (prov.find(L"NVIDIA") != std::wstring::npos || prov.find(L"Advanced Micro Devices") != std::wstring::npos ||
            prov.find(L"AMD") != std::wstring::npos) {
            return trim_wide(*desc);
        }
        if (fallback.empty()) fallback = trim_wide(*desc);
    }
    return fallback.empty() ? L"Unknown GPU" : fallback;
}
} // namespace

std::wstring SystemSummary::one_line() const {
    return cpu_name + L"  |  " + gpu_name + L"  |  RAM " +
           std::to_wstring(ram_used_mb) + L"/" + std::to_wstring(ram_total_mb) + L" MB (" +
           std::to_wstring(ram_load_pct) + L"%)  |  " + os_version;
}

SystemSummary query_system_summary() {
    SystemSummary out;

    auto cpu = reg::read_string(HKEY_LOCAL_MACHINE,
        L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString");
    out.cpu_name = cpu ? trim_wide(*cpu) : L"Unknown CPU";
    out.gpu_name = query_primary_gpu();

    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    out.logical_cpus = si.dwNumberOfProcessors;

    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        out.ram_total_mb = ms.ullTotalPhys / (1024ULL * 1024ULL);
        unsigned long long avail_mb = ms.ullAvailPhys / (1024ULL * 1024ULL);
        out.ram_used_mb = (out.ram_total_mb > avail_mb) ? (out.ram_total_mb - avail_mb) : 0;
        out.ram_load_pct = ms.dwMemoryLoad;
    }

    constexpr wchar_t kCv[] = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    auto disp = reg::read_string(HKEY_LOCAL_MACHINE, kCv, L"DisplayVersion").value_or(L"");
    auto build = reg::read_string(HKEY_LOCAL_MACHINE, kCv, L"CurrentBuildNumber").value_or(L"");
    int build_num = build.empty() ? 0 : _wtoi(build.c_str());
    std::wstring win_name = (build_num >= 22000) ? L"Win 11" : L"Win 10";
    out.os_version = win_name + (disp.empty() ? L"" : (L" " + disp)) +
                     (build.empty() ? L"" : (L" (Build " + build + L")"));
    return out;
}

} // namespace maxopt
