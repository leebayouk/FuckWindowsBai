#include "core/troubleshooter.hpp"
#include "core/pure_logic.hpp"
#include "core/service_util.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

#include <shellapi.h>
#include <shlobj.h>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace maxopt {

namespace {
bool run_hidden_cmd(const std::wstring& cmdline, DWORD timeout_ms = 60000) {
    std::wstring cmd = cmdline;
    STARTUPINFOW si{sizeof(si)};
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    UniqueHandle hp(pi.hProcess), ht(pi.hThread);
    WaitForSingleObject(hp.h, timeout_ms);
    DWORD code = 1;
    GetExitCodeProcess(hp.h, &code);
    return code == 0;
}

bool run_hidden_ps(const std::wstring& ps_cmd, DWORD timeout_ms = 60000) {
    return run_hidden_cmd(
        L"powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -Command \"" + ps_cmd + L"\"",
        timeout_ms);
}

std::filesystem::path known_folder(REFKNOWNFOLDERID id) {
    wchar_t* raw = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &raw)) && raw) {
        std::filesystem::path p(raw);
        CoTaskMemFree(raw);
        return p;
    }
    return {};
}

bool read_file_text(const std::filesystem::path& p, std::string& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

bool write_file_text(const std::filesystem::path& p, const std::string& data) {
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write(data.data(), static_cast<std::streamsize>(data.size()));
    return f.good();
}

void start_service_best_effort(const wchar_t* sname) {
    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT));
    if (!scm) return;
    UniqueScHandle sh(OpenServiceW(scm.h, sname, SERVICE_START));
    if (sh) StartServiceW(sh.h, 0, nullptr);
}

void restart_service_best_effort(const wchar_t* sname) {
    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT));
    if (!scm) return;
    UniqueScHandle sh(OpenServiceW(scm.h, sname, SERVICE_STOP | SERVICE_START));
    if (!sh) return;
    SERVICE_STATUS st{};
    ControlService(sh.h, SERVICE_CONTROL_STOP, &st);
    Sleep(300);
    StartServiceW(sh.h, 0, nullptr);
}

void restore_per_user_service_family(const wchar_t* base_name, DWORD target_start) {
    service_util::set_service_start_type(base_name, target_start, false);
    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT | SC_MANAGER_ENUMERATE_SERVICE));
    if (!scm) return;
    DWORD needed = 0, count = 0, resume = 0;
    EnumServicesStatusExW(scm.h, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_STATE_ALL,
                          nullptr, 0, &needed, &count, &resume, nullptr);
    if (needed == 0) return;
    std::vector<BYTE> buf(needed);
    if (!EnumServicesStatusExW(scm.h, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_STATE_ALL,
                               buf.data(), needed, &needed, &count, &resume, nullptr)) {
        return;
    }
    auto* list = reinterpret_cast<ENUM_SERVICE_STATUS_PROCESSW*>(buf.data());
    for (DWORD i = 0; i < count; ++i) {
        std::wstring sname = list[i].lpServiceName ? list[i].lpServiceName : L"";
        if (!sname.empty() && logic::matches_per_user_service_instance(sname, base_name)) {
            service_util::set_service_start_type(sname.c_str(), target_start, false);
            start_service_best_effort(sname.c_str());
        }
    }
}
} // namespace

Troubleshooter::Troubleshooter() {
    items_ = {
        {
            0, L"fix_snip_clipboard",
            L"Fix Snip & Sketch (Win+Shift+S) & Clipboard History",
            L"Use this if Win+Shift+S, Snipping Tool, or Win+V Clipboard History stopped responding.",
            L"Re-enables BackgroundAccessApplications, restores CaptureService & cbdhsvc (+ active user instances) to Manual, and starts them.",
            false
        },
        {
            1, L"fix_discord_spotify_video",
            L"Fix Discord, Spotify & Steam Video/Clip Freezing",
            L"Use this if clips, streams, or embedded videos freeze, stay black, or fail to play in Discord, Spotify, or Steam.",
            L"Re-enables Hardware Acceleration in Discord settings.json, Spotify prefs, and Steam WebHelper registry keys.",
            false
        },
        {
            2, L"fix_store_xbox",
            L"Fix Microsoft Store, Xbox App & Gaming Services",
            L"Use this if Microsoft Store will not open, downloads stay stuck, or Xbox Game Pass games fail to launch.",
            L"Re-enables AppXSvc, InstallService, GamingServices, GamingServicesNet, wuauserv, and UsoSvc, then triggers wsreset -i.",
            true
        },
        {
            3, L"fix_explorer_start",
            L"Fix Frozen Start Menu, Taskbar & File Search (Restart Explorer)",
            L"Use this if the Start Menu, taskbar, context menu, or Windows Search stops responding.",
            L"Re-enables Windows Search (WSearch), cleanly restarts explorer.exe, and refreshes Shell hosts.",
            false
        },
        {
            4, L"fix_audio",
            L"Fix Audio Crackle, No Sound or Missing Microphone",
            L"Use this if sound cuts out, crackles, or voice chat lowers game volume unexpectedly.",
            L"Re-enables and restarts AudioSrv & AudioEndpointBuilder and restores default Windows audio ducking.",
            false
        },
        {
            5, L"fix_network",
            L"Fix Internet, High Ping Spikes & Stuck Network",
            L"Use this if web pages fail to load, games disconnect, or DNS/Winsock feels broken after network tweaks.",
            L"Flushes DNS/ARP, resets Winsock & TCP/IP, restores automatic DHCP DNS, and re-enables the Ndu driver.",
            true
        },
        {
            6, L"fix_windows_update",
            L"Fix Windows Update & Driver Downloads",
            L"Use this if Windows Update shows 'managed by your organization' or fails to install patches/drivers.",
            L"Clears Windows Update block policies and re-enables wuauserv, UsoSvc, and BITS.",
            true
        },
        {
            7, L"fix_printer_bt_hello",
            L"Fix Printer, Bluetooth Devices or Windows Hello",
            L"Use this if printing, Print-to-PDF, Bluetooth headphones/controllers, or fingerprint/Face unlock stopped working.",
            L"Re-enables and starts Print Spooler (Spooler), Bluetooth (bthserv), and Biometrics (WbioSrvc).",
            false
        },
        {
            8, L"fix_dism_sfc",
            L"Repair Corrupted Windows System Files (DISM + SFC)",
            L"Use this if Windows throws missing DLL errors, crashes, or broken built-in features.",
            L"Runs DISM /Online /Cleanup-Image /RestoreHealth followed by sfc /scannow in the background (may take 3-8 minutes).",
            true
        }
    };
}

TweakResult Troubleshooter::launch_system_restore_ui() {
    HINSTANCE rc = ShellExecuteW(nullptr, L"open", L"rstrui.exe", nullptr, nullptr, SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(rc) <= 32) {
        return {false, false, L"Could not launch Windows System Restore (rstrui.exe)"};
    }
    return {true, false, L"Launched Windows System Restore (rstrui.exe)"};
}

TweakResult Troubleshooter::run_fix(size_t index, SnapshotManager&) {
    switch (index) {
        case 0: { // Snip & Sketch + Clipboard History
            reg::write_dword(HKEY_CURRENT_USER,
                L"Software\\Microsoft\\Windows\\CurrentVersion\\BackgroundAccessApplications",
                L"GlobalUserDisabled", 0);
            restore_per_user_service_family(L"CaptureService", SERVICE_DEMAND_START);
            restore_per_user_service_family(L"cbdhsvc", SERVICE_AUTO_START);
            return {true, false, L"Restored Snip & Sketch (Win+Shift+S) and Clipboard History (sign out/reboot if hotkey needs refresh)"};
        }
        case 1: { // Discord, Spotify & Steam video/clip freezing
            int fixed = 0;
            auto roaming = known_folder(FOLDERID_RoamingAppData);
            if (!roaming.empty()) {
                auto disc = roaming / L"discord" / L"settings.json";
                std::string body;
                if (read_file_text(disc, body)) {
                    body = logic::patch_json_bool_field(body, "enableHardwareAcceleration", true);
                    if (write_file_text(disc, body)) ++fixed;
                }
                auto spot = roaming / L"Spotify" / L"prefs";
                std::string sbody;
                if (read_file_text(spot, sbody)) {
                    sbody = logic::patch_kv_line(sbody, "ui.hardware_acceleration", "true", '=', false);
                    if (write_file_text(spot, sbody)) ++fixed;
                }
            }
            HKEY raw = nullptr;
            if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", 0, KEY_SET_VALUE, &raw) == ERROR_SUCCESS) {
                RegCloseKey(raw);
                reg::write_dword(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"GPUAccelWebViewsV3", 1);
                reg::write_dword(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"H264HWAccel", 1);
                ++fixed;
            }
            return {true, false, L"Re-enabled Hardware Acceleration on " + std::to_wstring(fixed) +
                                 L" app(s) (Discord/Spotify/Steam). Restart those apps to fix clip playback."};
        }
        case 2: { // Microsoft Store, Xbox & Gaming Services
            const wchar_t* svcs[] = {
                L"AppXSvc", L"InstallService", L"GamingServices", L"GamingServicesNet", L"wuauserv", L"UsoSvc"
            };
            int ok = 0;
            for (const wchar_t* s : svcs) {
                if (service_util::set_service_start_type(s, SERVICE_DEMAND_START, false).ok) {
                    start_service_best_effort(s);
                    ++ok;
                }
            }
            run_hidden_ps(L"Start-Process wsreset.exe -ArgumentList '-i' -ErrorAction SilentlyContinue", 20000);
            return {ok > 0, true, L"Re-enabled " + std::to_wstring(ok) + L"/6 Store & Gaming services and triggered wsreset -i (reboot recommended)"};
        }
        case 3: { // Restart Explorer + WSearch
            service_util::set_service_start_type(L"WSearch", SERVICE_AUTO_START, false);
            start_service_best_effort(L"WSearch");
            run_hidden_cmd(L"taskkill.exe /F /IM explorer.exe", 10000);
            Sleep(400);
            ShellExecuteW(nullptr, L"open", L"explorer.exe", nullptr, nullptr, SW_SHOWNORMAL);
            return {true, false, L"Restarted Windows Explorer and re-enabled Windows Search"};
        }
        case 4: { // Audio fix
            reg::write_dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Multimedia\\Audio", L"UserDuckingPreference", 1);
            service_util::set_service_start_type(L"AudioEndpointBuilder", SERVICE_AUTO_START, false);
            service_util::set_service_start_type(L"AudioSrv", SERVICE_AUTO_START, false);
            restart_service_best_effort(L"AudioEndpointBuilder");
            restart_service_best_effort(L"AudioSrv");
            return {true, false, L"Restarted Windows Audio services and restored default audio settings"};
        }
        case 5: { // Network fix
            service_util::set_service_start_type(L"Ndu", SERVICE_AUTO_START, false);
            run_hidden_cmd(L"ipconfig.exe /flushdns", 15000);
            run_hidden_cmd(L"arp.exe -d *", 15000);
            run_hidden_cmd(L"netsh.exe winsock reset", 20000);
            run_hidden_cmd(L"netsh.exe int ip reset", 20000);
            run_hidden_ps(
                L"Get-NetAdapter | Where-Object { $_.Status -eq 'Up' } | ForEach-Object { "
                L"  Set-DnsClientServerAddress -InterfaceIndex $_.ifIndex -ResetServerAddresses -ErrorAction SilentlyContinue }",
                25000);
            reg::delete_value(HKEY_LOCAL_MACHINE, L"SOFTWARE\\FuckWindowsBai", L"AppliedDnsProvider");
            return {true, true, L"Flushed DNS/ARP, reset Winsock & TCP/IP, restored DHCP DNS, and re-enabled Ndu (reboot required)"};
        }
        case 6: { // Windows Update fix
            constexpr wchar_t kAuKey[] = L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsUpdate\\AU";
            constexpr wchar_t kWuKey[] = L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsUpdate";
            reg::delete_value(HKEY_LOCAL_MACHINE, kAuKey, L"NoAutoUpdate");
            reg::delete_value(HKEY_LOCAL_MACHINE, kAuKey, L"AUOptions");
            reg::delete_value(HKEY_LOCAL_MACHINE, kWuKey, L"ExcludeWUDriversInQualityUpdate");
            reg::delete_value(HKEY_LOCAL_MACHINE, kWuKey, L"DoNotConnectToWindowsUpdateInternetLocations");
            int ok = 0;
            for (const wchar_t* s : {L"wuauserv", L"UsoSvc", L"BITS"}) {
                if (service_util::set_service_start_type(s, SERVICE_DEMAND_START, false).ok) {
                    start_service_best_effort(s);
                    ++ok;
                }
            }
            return {true, true, L"Cleared Windows Update block policies and re-enabled " + std::to_wstring(ok) + L"/3 update services"};
        }
        case 7: { // Printer, Bluetooth, Windows Hello
            int ok = 0;
            if (service_util::set_service_start_type(L"Spooler", SERVICE_AUTO_START, false).ok) {
                start_service_best_effort(L"Spooler");
                ++ok;
            }
            for (const wchar_t* s : {L"bthserv", L"WbioSrvc"}) {
                if (service_util::set_service_start_type(s, SERVICE_DEMAND_START, false).ok) {
                    start_service_best_effort(s);
                    ++ok;
                }
            }
            return {ok > 0, false, L"Re-enabled and started " + std::to_wstring(ok) + L"/3 services (Print Spooler, Bluetooth, Biometrics)"};
        }
        case 8: { // DISM + SFC
            bool dism_ok = run_hidden_cmd(L"DISM.exe /Online /Cleanup-Image /RestoreHealth", 600000);
            bool sfc_ok  = run_hidden_cmd(L"sfc.exe /scannow", 600000);
            return {dism_ok || sfc_ok, true,
                    std::wstring(L"System file repair finished (DISM: ") + (dism_ok ? L"OK" : L"Check CBS.log") +
                    L", SFC: " + (sfc_ok ? L"OK" : L"Check CBS.log") + L"; reboot recommended)"};
        }
        default:
            return {false, false, L"Unknown troubleshooter action"};
    }
}

} // namespace maxopt
