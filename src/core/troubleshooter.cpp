#include "core/troubleshooter.hpp"
#include "core/pure_logic.hpp"
#include "core/service_util.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

#include <shellapi.h>
#include <shlobj.h>
#include <cstdio>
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
        },
        {
            9, L"fix_gpu_display",
            L"Fix Game Crashes, Black Screen or Alt-Tab Flicker (GPU / MPO / HAGS)",
            L"Use this if games crash on launch, black-screen on Alt-Tab, or flicker after GPU/display tweaks.",
            L"Restores Windows MPO (deletes OverlayTestMode), sets HAGS back to default, and resets GPU P-State/ULPS overrides.",
            true
        },
        {
            10, L"fix_usb_input",
            L"Fix USB Disconnects, Controller Dropouts or Mouse Stutter",
            L"Use this if your mouse, keyboard, headset, or controller randomly disconnects or stutters.",
            L"Restores default USB hub/HID power settings and re-enables standard USB selective suspend defaults.",
            true
        },
        {
            11, L"fix_visual_fonts",
            L"Fix Blurry Text, Missing Thumbnails or Ugly Windows UI",
            L"Use this if fonts look jagged, folder thumbnails vanished, or window dragging looks broken after visual tweaks.",
            L"Restores ClearType font smoothing, file thumbnails, window animations, and default VisualFX settings.",
            false
        },
        {
            12, L"fix_defender_security",
            L"Fix Windows Security / Defender Won't Open or Blank Screen",
            L"Use this if Windows Security shows a blank page or refuses to turn Real-Time Protection back on.",
            L"Clears Defender disable policies, restores SecurityHealth startup, and re-enables WinDefend, SecurityHealthService & wscsvc.",
            true
        },
        {
            13, L"fix_vanguard_anticheat",
            L"Fix VALORANT Error VAN -81 & Riot Vanguard (vgc / Firewall / Time / BCD)",
            L"Use this if VALORANT pops up VAN -81 or Vanguard fails to connect or start its anti-cheat service.",
            L"Sets vgc to Automatic & starts it, ensures vgk=System, allows vgc.exe in Firewall/Defender, syncs Windows Time, flushes DNS, and resets BCD/mitigations.",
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
        case 9: { // GPU / MPO / HAGS / Display reset
            reg::delete_value(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\Dwm", L"OverlayTestMode");
            reg::write_dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers", L"HwSchMode", 2);
            reg::delete_value(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers", L"TdrDelay");
            constexpr wchar_t kDispClass[] = L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}";
            for (int idx = 0; idx < 8; ++idx) {
                wchar_t sub[16]{};
                swprintf_s(sub, L"%04d", idx);
                std::wstring key = std::wstring(kDispClass) + L"\\" + sub;
                HKEY h = nullptr;
                if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key.c_str(), 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &h) != ERROR_SUCCESS) continue;
                RegCloseKey(h);
                reg::delete_value(HKEY_LOCAL_MACHINE, key.c_str(), L"DisableDynamicPstate");
                reg::delete_value(HKEY_LOCAL_MACHINE, key.c_str(), L"RmGpsPsEnablePerCpuCoreDpc");
                if (reg::read_dword(HKEY_LOCAL_MACHINE, key.c_str(), L"EnableUlps").has_value()) {
                    reg::write_dword(HKEY_LOCAL_MACHINE, key.c_str(), L"EnableUlps", 1);
                }
            }
            return {true, true, L"Restored MPO, HAGS, and GPU driver P-State/ULPS defaults (reboot required)"};
        }
        case 10: { // USB & Input power reset
            reg::delete_value(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\USB", L"DisableSelectiveSuspend");
            run_hidden_cmd(L"powercfg.exe /setacvalueindex SCHEME_CURRENT 2a737441-1930-4402-8d77-b2bebba308a3 48e6b7a6-50f5-4782-a5d4-53bb8f07e226 1", 15000);
            run_hidden_cmd(L"powercfg.exe /setactive SCHEME_CURRENT", 15000);
            return {true, true, L"Restored default USB selective suspend and hub power settings (reboot recommended)"};
        }
        case 11: { // Visual effects, ClearType & thumbnails reset
            reg::write_string(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"FontSmoothing", L"2");
            reg::write_dword(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"FontSmoothingType", 2);
            reg::write_dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"IconsOnly", 0);
            reg::write_dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\VisualEffects", L"VisualFXSetting", 0);
            reg::write_string(HKEY_CURRENT_USER, L"Control Panel\\Desktop\\WindowMetrics", L"MinAnimate", L"1");
            SystemParametersInfoW(SPI_SETFONTSMOOTHING, TRUE, nullptr, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
            return {true, false, L"Restored ClearType font smoothing, thumbnails, and default Windows visual effects"};
        }
        case 12: { // Windows Security / Defender reset
            constexpr wchar_t kDefPol[] = L"SOFTWARE\\Policies\\Microsoft\\Windows Defender";
            constexpr wchar_t kRtPol[]  = L"SOFTWARE\\Policies\\Microsoft\\Windows Defender\\Real-Time Protection";
            reg::delete_value(HKEY_LOCAL_MACHINE, kDefPol, L"DisableAntiSpyware");
            reg::delete_value(HKEY_LOCAL_MACHINE, kDefPol, L"DisableRealtimeMonitoring");
            reg::delete_value(HKEY_LOCAL_MACHINE, kRtPol, L"DisableRealtimeMonitoring");
            reg::delete_value(HKEY_LOCAL_MACHINE, kRtPol, L"DisableBehaviorMonitoring");
            reg::write_string(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run",
                              L"SecurityHealth", L"%windir%\\system32\\SecurityHealthSystray.exe");
            int ok = 0;
            for (const wchar_t* s : {L"WinDefend", L"SecurityHealthService", L"wscsvc"}) {
                if (service_util::set_service_start_type(s, SERVICE_AUTO_START, false).ok) {
                    start_service_best_effort(s);
                    ++ok;
                }
            }
            return {true, true, L"Cleared Defender disable policies and re-enabled " + std::to_wstring(ok) + L"/3 security services (reboot required)"};
        }
        case 13: { // VALORANT VAN -81 & Riot Vanguard full recovery
            // 1. Set vgc to Automatic and vgk to System start (fixes VAN -81 service start failure)
            service_util::set_service_start_type(L"vgc", SERVICE_AUTO_START, false);
            service_util::set_service_start_type(L"vgk", SERVICE_SYSTEM_START, false);

            // 2. Ensure core Windows services required by Vanguard & TLS handshake are running
            for (const wchar_t* s : {L"EventLog", L"BFE", L"mpssvc", L"CryptSvc", L"Dnscache", L"W32Time"}) {
                service_util::set_service_start_type(s, SERVICE_AUTO_START, false);
                start_service_best_effort(s);
            }
            run_hidden_cmd(L"w32tm.exe /resync /force", 10000);
            run_hidden_cmd(L"ipconfig.exe /flushdns", 10000);

            // 3. Allow Riot Vanguard binaries through Windows Firewall & Defender exclusions
            run_hidden_ps(
                L"$vg='C:\\Program Files\\Riot Vanguard'; "
                L"if(Test-Path $vg){ "
                L"  Add-MpPreference -ExclusionPath $vg -ErrorAction SilentlyContinue; "
                L"  foreach($exe in @('vgc.exe','vgtray.exe')){ "
                L"    $fp=Join-Path $vg $exe; "
                L"    if(Test-Path $fp){ "
                L"      $rn='Riot Vanguard ' + $exe; "
                L"      if(-not (Get-NetFirewallRule -DisplayName $rn -ErrorAction SilentlyContinue)){ "
                L"        New-NetFirewallRule -DisplayName $rn -Direction Inbound -Program $fp -Action Allow -Profile Any -ErrorAction SilentlyContinue | Out-Null; "
                L"        New-NetFirewallRule -DisplayName ($rn + ' Out') -Direction Outbound -Program $fp -Action Allow -Profile Any -ErrorAction SilentlyContinue | Out-Null; "
                L"      } "
                L"    } "
                L"  } "
                L"}",
                25000);

            // 4. Clean BCD flags & CPU mitigation overrides that can block Vanguard
            run_hidden_cmd(L"bcdedit.exe /deletevalue disabledynamictick", 15000);
            run_hidden_cmd(L"bcdedit.exe /set testsigning off", 15000);
            run_hidden_cmd(L"bcdedit.exe /set nointegritychecks off", 15000);
            constexpr wchar_t kMemMgr[] = L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management";
            reg::delete_value(HKEY_LOCAL_MACHINE, kMemMgr, L"FeatureSettingsOverride");
            reg::delete_value(HKEY_LOCAL_MACHINE, kMemMgr, L"FeatureSettingsOverrideMask");

            // 5. Attempt to start vgc now (up to 3 tries)
            for (int attempt = 0; attempt < 3; ++attempt) {
                start_service_best_effort(L"vgc");
                Sleep(400);
            }
            return {true, true, L"Fixed VAN -81: vgc set to Automatic, Firewall/Defender rules added, Windows Time synced & BCD reset (reboot required)"};
        }
        default:
            return {false, false, L"Unknown troubleshooter action"};
    }
}

} // namespace maxopt
