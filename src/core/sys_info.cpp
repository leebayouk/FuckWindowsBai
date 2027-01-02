#include "core/sys_info.hpp"
#include "core/pure_logic.hpp"
#include "core/win_raii.hpp"

#include <powrprof.h>
#include <shlobj.h>
#include <winioctl.h>
#include <algorithm>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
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

bool detect_volume_is_ssd(wchar_t drive_letter) {
    std::wstring vol = L"\\\\.\\";
    vol.push_back(static_cast<wchar_t>(std::towupper(drive_letter)));
    vol.push_back(L':');
    UniqueHandle h(CreateFileW(vol.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE,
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

bool service_key_exists(const wchar_t* svc_name) {
    std::wstring path = std::wstring(L"SYSTEM\\CurrentControlSet\\Services\\") + svc_name;
    HKEY raw = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, path.c_str(), 0, KEY_QUERY_VALUE, &raw) == ERROR_SUCCESS) {
        RegCloseKey(raw);
        return true;
    }
    return false;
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

logic::SmbiosRamInfo query_smbios_ram_info() {
    constexpr DWORD kRsmb = ('R' << 24) | ('S' << 16) | ('M' << 8) | 'B';
    UINT needed = GetSystemFirmwareTable(kRsmb, 0, nullptr, 0);
    if (needed < 12 || needed > 4U * 1024U * 1024U) return {};
    std::vector<unsigned char> buf(needed);
    UINT got = GetSystemFirmwareTable(kRsmb, 0, buf.data(), needed);
    if (got < 12) return {};
    return logic::parse_smbios_ram_info(buf.data(), got);
}

bool detect_vbs_hvci_active() {
    auto vbs = reg::read_dword(HKEY_LOCAL_MACHINE,
        L"SYSTEM\\CurrentControlSet\\Control\\DeviceGuard", L"EnableVirtualizationBasedSecurity");
    auto hvci = reg::read_dword(HKEY_LOCAL_MACHINE,
        L"SYSTEM\\CurrentControlSet\\Control\\DeviceGuard\\Scenarios\\HypervisorEnforcedCodeIntegrity", L"Enabled");
    return (vbs && *vbs == 1) || (hvci && *hvci == 1);
}
} // namespace

std::wstring AntiCheatStatus::summary_line() const {
    if (!any()) return L"None detected";
    std::wstring out;
    auto add = [&](const wchar_t* s) {
        if (!out.empty()) out += L", ";
        out += s;
    };
    if (has_vanguard) add(L"Riot Vanguard");
    if (has_faceit)   add(L"FACEIT AC");
    if (has_eac)      add(L"Easy Anti-Cheat");
    if (has_battleye) add(L"BattlEye");
    return out;
}

MonitorRefreshInfo detect_primary_monitor_refresh() {
    MonitorRefreshInfo info;
    DISPLAY_DEVICEW dd{};
    dd.cb = sizeof(dd);
    std::wstring primary_dev;
    for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &dd, 0); ++i) {
        if ((dd.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) != 0) {
            primary_dev = dd.DeviceName;
            break;
        }
    }
    const wchar_t* dev_ptr = primary_dev.empty() ? nullptr : primary_dev.c_str();
    info.device_name = primary_dev;

    DEVMODEW cur{};
    cur.dmSize = sizeof(cur);
    if (!EnumDisplaySettingsW(dev_ptr, ENUM_CURRENT_SETTINGS, &cur)) {
        return info;
    }
    info.width = cur.dmPelsWidth;
    info.height = cur.dmPelsHeight;
    info.current_hz = cur.dmDisplayFrequency;
    info.max_hz = cur.dmDisplayFrequency;

    DEVMODEW mode{};
    mode.dmSize = sizeof(mode);
    for (DWORD m = 0; EnumDisplaySettingsW(dev_ptr, m, &mode); ++m) {
        if (mode.dmPelsWidth == cur.dmPelsWidth &&
            mode.dmPelsHeight == cur.dmPelsHeight &&
            mode.dmBitsPerPel == cur.dmBitsPerPel &&
            mode.dmDisplayFrequency > info.max_hz &&
            mode.dmDisplayFrequency <= 540) {
            info.max_hz = mode.dmDisplayFrequency;
        }
    }
    return info;
}

bool apply_primary_monitor_max_refresh(std::wstring& msg_out) {
    auto info = detect_primary_monitor_refresh();
    if (info.current_hz == 0 || info.max_hz <= info.current_hz) {
        msg_out = L"Primary monitor is already running at its maximum refresh rate (" +
                  std::to_wstring(info.current_hz) + L" Hz)";
        return true;
    }
    const wchar_t* dev_ptr = info.device_name.empty() ? nullptr : info.device_name.c_str();
    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    if (!EnumDisplaySettingsW(dev_ptr, ENUM_CURRENT_SETTINGS, &dm)) {
        msg_out = L"Could not read current display mode";
        return false;
    }
    dm.dmDisplayFrequency = info.max_hz;
    dm.dmFields = DM_DISPLAYFREQUENCY;

    LONG test_rc = ChangeDisplaySettingsExW(dev_ptr, &dm, nullptr, CDS_TEST, nullptr);
    if (test_rc != DISP_CHANGE_SUCCESSFUL) {
        msg_out = L"Display driver rejected " + std::to_wstring(info.max_hz) + L" Hz mode test";
        return false;
    }
    LONG rc = ChangeDisplaySettingsExW(dev_ptr, &dm, nullptr, CDS_UPDATEREGISTRY, nullptr);
    if (rc != DISP_CHANGE_SUCCESSFUL) {
        msg_out = L"Failed to apply " + std::to_wstring(info.max_hz) + L" Hz refresh rate";
        return false;
    }
    msg_out = L"Switched primary display from " + std::to_wstring(info.current_hz) +
              L" Hz to " + std::to_wstring(info.max_hz) + L" Hz (" +
              std::to_wstring(info.width) + L"x" + std::to_wstring(info.height) + L")";
    return true;
}

AntiCheatStatus detect_installed_anti_cheats() {
    AntiCheatStatus ac;
    ac.has_vanguard = service_key_exists(L"vgk") || service_key_exists(L"vgc");
    ac.has_faceit   = service_key_exists(L"FACEIT") || service_key_exists(L"FACEITService");
    ac.has_eac      = service_key_exists(L"EasyAntiCheat") || service_key_exists(L"EasyAntiCheat_EOS");
    ac.has_battleye = service_key_exists(L"BEService") || service_key_exists(L"BEDaisy");
    return ac;
}

std::vector<GameDriveHealth> scan_game_drives() {
    std::set<wchar_t> letters;
    wchar_t sys_dir[MAX_PATH]{};
    if (GetWindowsDirectoryW(sys_dir, MAX_PATH) >= 2) {
        letters.insert(static_cast<wchar_t>(std::towupper(sys_dir[0])));
    }

    auto steam_path = reg::read_string(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Valve\\Steam", L"InstallPath");
    if (!steam_path) steam_path = reg::read_string(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath");
    if (steam_path && !steam_path->empty()) {
        letters.insert(static_cast<wchar_t>(std::towupper((*steam_path)[0])));
        std::filesystem::path vdf = std::filesystem::path(*steam_path) / L"steamapps" / L"libraryfolders.vdf";
        std::ifstream in(vdf, std::ios::binary);
        if (in) {
            std::ostringstream ss;
            ss << in.rdbuf();
            for (const auto& p : logic::parse_steam_library_paths_vdf(ss.str())) {
                if (p.size() >= 2 && p[1] == ':') {
                    letters.insert(static_cast<wchar_t>(std::towupper(static_cast<unsigned char>(p[0]))));
                }
            }
        }
    }

    wchar_t* prog_data = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_ProgramData, 0, nullptr, &prog_data)) && prog_data) {
        std::filesystem::path pd(prog_data);
        CoTaskMemFree(prog_data);
        std::error_code ec;
        std::filesystem::path epic_dir = pd / L"Epic" / L"EpicGamesLauncher" / L"Data" / L"Manifests";
        if (std::filesystem::exists(epic_dir, ec)) {
            for (auto& ent : std::filesystem::directory_iterator(epic_dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
                if (ent.path().extension() != L".item") continue;
                std::ifstream in(ent.path(), std::ios::binary);
                if (!in) continue;
                std::ostringstream ss;
                ss << in.rdbuf();
                auto info = logic::parse_epic_manifest_info(ss.str());
                if (info.install_location.size() >= 2 && info.install_location[1] == ':') {
                    letters.insert(static_cast<wchar_t>(std::towupper(static_cast<unsigned char>(info.install_location[0]))));
                }
            }
        }
    }

    std::vector<GameDriveHealth> out;
    for (wchar_t ch : letters) {
        if (ch < L'A' || ch > L'Z') continue;
        std::wstring root;
        root.push_back(ch);
        root += L":\\";
        if (GetDriveTypeW(root.c_str()) != DRIVE_FIXED) continue;

        ULARGE_INTEGER avail{}, total{}, free_b{};
        if (!GetDiskFreeSpaceExW(root.c_str(), &avail, &total, &free_b) || total.QuadPart == 0) continue;

        GameDriveHealth dh;
        dh.drive_root = root;
        dh.free_gb  = avail.QuadPart / (1024ULL * 1024ULL * 1024ULL);
        dh.total_gb = total.QuadPart / (1024ULL * 1024ULL * 1024ULL);
        dh.free_pct = logic::compute_drive_free_pct(avail.QuadPart, total.QuadPart);
        dh.is_ssd   = detect_volume_is_ssd(ch);
        out.push_back(std::move(dh));
    }
    return out;
}

std::wstring SystemSummary::one_line() const {
    return cpu_name + L"  |  " + gpu_name + L"  |  RAM " +
           std::to_wstring(ram_used_mb) + L"/" + std::to_wstring(ram_total_mb) + L" MB (" +
           std::to_wstring(ram_load_pct) + L"%)  |  " + os_version;
}

std::wstring SystemSummary::health_line(int proc_count) const {
    std::wstring hz = (monitor.current_hz > 0)
        ? (L"  |  Display: " + std::to_wstring(monitor.current_hz) + L" Hz")
        : L"";
    return L"Timer: " + logic::format_timer_ms(timer_cur_100ns) +
           L"  |  Free RAM: " + std::to_wstring(ram_avail_mb) + L" MB" +
           L"  |  Power: " + (power_plan_name.empty() ? L"Unknown" : power_plan_name) +
           hz +
           L"  |  Procs: " + std::to_wstring(proc_count);
}

std::wstring SystemSummary::hardware_profile_tag() const {
    std::wstring form = has_battery ? (on_battery ? L"Laptop (Battery)" : L"Laptop (AC)") : L"Desktop";
    std::wstring ram = logic::format_ram_tier_badge(ram_total_mb);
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
    wchar_t sys_dir[MAX_PATH]{};
    wchar_t sys_letter = (GetWindowsDirectoryW(sys_dir, MAX_PATH) >= 1) ? sys_dir[0] : L'C';
    out.has_ssd = detect_volume_is_ssd(sys_letter);
    query_timer_resolution(out.timer_cur_100ns, out.timer_min_100ns);
    out.power_plan_name = query_active_power_plan_name();
    out.monitor = detect_primary_monitor_refresh();
    out.anti_cheat = detect_installed_anti_cheats();
    out.game_drives = scan_game_drives();
    out.ram_hw = query_smbios_ram_info();
    out.vbs_hvci_enabled = detect_vbs_hvci_active();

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
