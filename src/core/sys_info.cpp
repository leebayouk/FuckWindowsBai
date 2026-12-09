#include "core/sys_info.hpp"
#include "core/pure_logic.hpp"
#include "core/win_raii.hpp"

#include <powrprof.h>
#include <winioctl.h>
#include <vector>

namespace maxopt {

namespace {
constexpr GUID kClassDisplay = {0x4d36e968, 0xe325, 0x11ce, {0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18}};

std::wstring trim_wide(std::wstring s) {
    while (!s.empty() && (s.front() == L' ' || s.front() == L'\t')) s.erase(s.begin());
    while (!s.empty() && (s.back() == L' ' || s.back() == L'\t')) s.pop_back();
    return s;
}

std::wstring read_dev_prop_str(HDEVINFO info, SP_DEVINFO_DATA* data, DWORD prop) {
    DWORD needed = 0;
    SetupDiGetDeviceRegistryPropertyW(info, data, prop, nullptr, nullptr, 0, &needed);
    if (needed == 0) return {};
    std::vector<BYTE> buf(needed);
    if (!SetupDiGetDeviceRegistryPropertyW(info, data, prop, nullptr, buf.data(), needed, nullptr)) {
        return {};
    }
    std::wstring out(reinterpret_cast<const wchar_t*>(buf.data()), needed / sizeof(wchar_t));
    while (!out.empty() && out.back() == L'\0') out.pop_back();
    return out;
}

void detect_gpus(SystemSummary& out) {
    std::wstring discrete_name;
    std::wstring fallback_name;

    // 1. Live present PCI display devices (avoids ghost entries from swapped GPUs)
    UniqueDevInfo dev_info(SetupDiGetClassDevsW(&kClassDisplay, L"PCI", nullptr, DIGCF_PRESENT));
    if (dev_info) {
        SP_DEVINFO_DATA data{};
        data.cbSize = sizeof(data);
        for (DWORD idx = 0; SetupDiEnumDeviceInfo(dev_info.h, idx, &data); ++idx) {
            std::wstring desc = trim_wide(read_dev_prop_str(dev_info.h, &data, SPDRP_DEVICEDESC));
            std::wstring mfg  = read_dev_prop_str(dev_info.h, &data, SPDRP_MFG);
            std::wstring hwid = read_dev_prop_str(dev_info.h, &data, SPDRP_HARDWAREID);

            bool is_nv  = logic::is_nvidia_adapter_match(mfg, hwid) || logic::contains_ci_wide(desc, L"nvidia") ||
                          logic::contains_ci_wide(desc, L"geforce");
            bool is_amd = logic::is_amd_adapter_match(mfg, hwid) || logic::contains_ci_wide(desc, L"radeon");

            if (is_nv) {
                out.has_nvidia_gpu = true;
                if (discrete_name.empty() && !desc.empty()) discrete_name = desc;
            }
            if (is_amd) {
                out.has_amd_gpu = true;
                if (discrete_name.empty() && !desc.empty()) discrete_name = desc;
            }
            if (fallback_name.empty() && !desc.empty()) fallback_name = desc;
        }
    }

    // 2. Fallback to Display Class registry if SetupAPI returned nothing (e.g., virtual display)
    if (!out.has_nvidia_gpu && !out.has_amd_gpu && fallback_name.empty()) {
        constexpr wchar_t kDispRoot[] =
            L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}";
        HKEY raw = nullptr;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kDispRoot, 0, KEY_ENUMERATE_SUB_KEYS, &raw) == ERROR_SUCCESS) {
            UniqueHKey root(raw);
            wchar_t sub[64]{};
            for (DWORD i = 0; ; ++i) {
                DWORD len = 64;
                if (RegEnumKeyExW(root.k, i, sub, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
                if (len != 4 || sub[0] < L'0' || sub[0] > L'9') continue;
                std::wstring full = std::wstring(kDispRoot) + L"\\" + sub;
                auto desc = reg::read_string(HKEY_LOCAL_MACHINE, full.c_str(), L"DriverDesc").value_or(L"");
                auto prov = reg::read_string(HKEY_LOCAL_MACHINE, full.c_str(), L"ProviderName").value_or(L"");
                auto mid  = reg::read_string(HKEY_LOCAL_MACHINE, full.c_str(), L"MatchingDeviceId").value_or(L"");
                if (desc.empty()) continue;
                if (logic::is_nvidia_adapter_match(prov, mid)) {
                    out.has_nvidia_gpu = true;
                    if (discrete_name.empty()) discrete_name = trim_wide(desc);
                } else if (logic::is_amd_adapter_match(prov, mid)) {
                    out.has_amd_gpu = true;
                    if (discrete_name.empty()) discrete_name = trim_wide(desc);
                }
                if (fallback_name.empty()) fallback_name = trim_wide(desc);
            }
        }
    }

    out.gpu_name = !discrete_name.empty() ? discrete_name
                 : (!fallback_name.empty() ? fallback_name : L"Unknown GPU");
}
using FnNtQueryTimerResolution = LONG(NTAPI*)(PULONG, PULONG, PULONG);

void query_timer_resolution(unsigned long& cur_100ns, unsigned long& min_100ns) {
    cur_100ns = 0;
    min_100ns = 0;
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) return;
    auto fn = reinterpret_cast<FnNtQueryTimerResolution>(GetProcAddress(ntdll, "NtQueryTimerResolution"));
    if (!fn) return;
    ULONG min_res = 0, max_res = 0, cur_res = 0;
    if (fn(&min_res, &max_res, &cur_res) == 0) {
        cur_100ns = cur_res;
        min_100ns = max_res;
    }
}

bool detect_system_drive_is_ssd() {
    UniqueHandle h(CreateFileW(L"\\\\.\\PhysicalDrive0", 0, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               nullptr, OPEN_EXISTING, 0, nullptr));
    if (!h) return true;
    STORAGE_PROPERTY_QUERY q{};
    q.PropertyId = StorageDeviceSeekPenaltyProperty;
    q.QueryType = PropertyStandardQuery;
    DEVICE_SEEK_PENALTY_DESCRIPTOR desc{};
    DWORD returned = 0;
    if (DeviceIoControl(h.h, IOCTL_STORAGE_QUERY_PROPERTY, &q, sizeof(q),
                        &desc, sizeof(desc), &returned, nullptr)) {
        return desc.IncursSeekPenalty == FALSE;
    }
    return true;
}

std::wstring query_active_power_plan_name() {
    GUID* active = nullptr;
    if (PowerGetActiveScheme(nullptr, &active) != ERROR_SUCCESS || !active) {
        return L"Unknown";
    }
    DWORD buf_sz = 0;
    PowerReadFriendlyName(nullptr, active, nullptr, nullptr, nullptr, &buf_sz);
    std::wstring name = L"Balanced";
    if (buf_sz > 0) {
        std::vector<BYTE> buf(buf_sz);
        if (PowerReadFriendlyName(nullptr, active, nullptr, nullptr, buf.data(), &buf_sz) == ERROR_SUCCESS) {
            name.assign(reinterpret_cast<const wchar_t*>(buf.data()), buf_sz / sizeof(wchar_t));
            while (!name.empty() && name.back() == L'\0') name.pop_back();
        }
    }
    LocalFree(active);
    return name.empty() ? L"Custom Plan" : name;
}
} // namespace

std::wstring SystemSummary::one_line() const {
    return cpu_name + L"  |  " + gpu_name + L"  |  RAM " +
           std::to_wstring(ram_used_mb) + L"/" + std::to_wstring(ram_total_mb) + L" MB (" +
           std::to_wstring(ram_load_pct) + L"%)  |  " + os_version;
}

std::wstring SystemSummary::health_line(int proc_count) const {
    return L"Timer: " + logic::format_timer_ms(timer_cur_100ns) +
           L"  |  Free RAM: " + std::to_wstring(ram_avail_mb) + L" MB" +
           L"  |  Power: " + (power_plan_name.empty() ? L"Unknown" : power_plan_name) +
           L"  |  Processes: " + std::to_wstring(proc_count);
}

std::wstring SystemSummary::hardware_profile_tag() const {
    std::wstring form = has_battery ? (on_battery ? L"Laptop (Battery)" : L"Laptop (AC)") : L"Desktop";
    std::wstring ram = low_ram ? L"8 GB Class" : L"16 GB+ RAM";
    std::wstring drv = has_ssd ? L"SSD/NVMe" : L"HDD";
    return form + L" | " + ram + L" | " + drv;
}

SystemSummary query_system_summary() {
    SystemSummary out;

    auto cpu = reg::read_string(HKEY_LOCAL_MACHINE,
        L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString");
    out.cpu_name = cpu ? trim_wide(*cpu) : L"Unknown CPU";
    detect_gpus(out);

    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    out.logical_cpus = si.dwNumberOfProcessors;

    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        out.ram_total_mb = ms.ullTotalPhys / (1024ULL * 1024ULL);
        out.ram_avail_mb = ms.ullAvailPhys / (1024ULL * 1024ULL);
        out.ram_used_mb = (out.ram_total_mb > out.ram_avail_mb) ? (out.ram_total_mb - out.ram_avail_mb) : 0;
        out.ram_load_pct = ms.dwMemoryLoad;
    }
    out.low_ram = (out.ram_total_mb > 0 && out.ram_total_mb <= 10240ULL);
    SYSTEM_POWER_STATUS sps{};
    if (GetSystemPowerStatus(&sps)) {
        out.has_battery = (sps.BatteryFlag != 128 && sps.BatteryFlag != 255);
        out.on_battery = (out.has_battery && sps.ACLineStatus == 0);
    }
    out.has_ssd = detect_system_drive_is_ssd();
    query_timer_resolution(out.timer_cur_100ns, out.timer_min_100ns);
    out.power_plan_name = query_active_power_plan_name();

    constexpr wchar_t kCv[] = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    auto disp = reg::read_string(HKEY_LOCAL_MACHINE, kCv, L"DisplayVersion").value_or(L"");
    auto build = reg::read_string(HKEY_LOCAL_MACHINE, kCv, L"CurrentBuildNumber").value_or(L"");
    int build_num = build.empty() ? 0 : _wtoi(build.c_str());
    std::wstring win_name = (build_num >= 22000) ? L"Win 11" : L"Win 10";
    out.os_version = win_name + (disp.empty() ? L"" : (L" " + disp)) +
                     (build.empty() ? L"" : (L" (Build " + build + L")"));
    return out;
}

void refresh_live_system_metrics(SystemSummary& summary) {
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        summary.ram_total_mb = ms.ullTotalPhys / (1024ULL * 1024ULL);
        summary.ram_avail_mb = ms.ullAvailPhys / (1024ULL * 1024ULL);
        summary.ram_used_mb = (summary.ram_total_mb > summary.ram_avail_mb)
            ? (summary.ram_total_mb - summary.ram_avail_mb) : 0;
        summary.ram_load_pct = ms.dwMemoryLoad;
    }
    SYSTEM_POWER_STATUS sps{};
    if (GetSystemPowerStatus(&sps)) {
        summary.has_battery = (sps.BatteryFlag != 128 && sps.BatteryFlag != 255);
        summary.on_battery = (summary.has_battery && sps.ACLineStatus == 0);
    }
    query_timer_resolution(summary.timer_cur_100ns, summary.timer_min_100ns);
    summary.power_plan_name = query_active_power_plan_name();
}

} // namespace maxopt
