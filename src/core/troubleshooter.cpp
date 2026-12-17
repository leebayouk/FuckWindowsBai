#include "core/troubleshooter.hpp"
#include "core/pure_logic.hpp"
#include "core/service_util.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"
#include "core/live_inspector.hpp"

#include <shellapi.h>
#include <shlobj.h>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>

namespace maxopt {

namespace {
bool run_hidden_cmd_ex(const std::wstring& cmdline, DWORD timeout_ms, bool& timed_out_out) {
    timed_out_out = false;
    std::wstring cmd = cmdline;
    STARTUPINFOW si{sizeof(si)};
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    UniqueHandle hp(pi.hProcess), ht(pi.hThread);
    DWORD wait_rc = WaitForSingleObject(hp.h, timeout_ms);
    if (wait_rc == WAIT_TIMEOUT) {
        timed_out_out = true;
        return false;
    }
    DWORD code = 1;
    GetExitCodeProcess(hp.h, &code);
    return code == 0;
}

bool run_hidden_cmd(const std::wstring& cmdline, DWORD timeout_ms = 60000) {
    bool timed_out = false;
    return run_hidden_cmd_ex(cmdline, timeout_ms, timed_out);
}

UniqueHandle capture_shell_primary_token() {
    HWND shell_wnd = GetShellWindow();
    if (!shell_wnd) return {};
    DWORD shell_pid = 0;
    GetWindowThreadProcessId(shell_wnd, &shell_pid);
    if (shell_pid == 0) return {};
    UniqueHandle shell_proc(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, shell_pid));
    if (!shell_proc) return {};
    HANDLE raw_tok = nullptr;
    if (!OpenProcessToken(shell_proc.h, TOKEN_DUPLICATE, &raw_tok)) return {};
    UniqueHandle shell_tok(raw_tok);
    HANDLE dup_tok = nullptr;
    if (!DuplicateTokenEx(shell_tok.h, TOKEN_ASSIGN_PRIMARY | TOKEN_DUPLICATE | TOKEN_QUERY | TOKEN_ADJUST_DEFAULT | TOKEN_ADJUST_SESSIONID,
                          nullptr, SecurityImpersonation, TokenPrimary, &dup_tok)) {
        return {};
    }
    return UniqueHandle(dup_tok);
}

bool launch_non_elevated_with_token(HANDLE user_token, const std::wstring& app_path, const std::wstring& args = L"") {
    if (!user_token) return false;
    std::wstring cmd = L"\"" + app_path + L"\"";
    if (!args.empty()) {
        cmd += L" ";
        cmd += args;
    }
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessWithTokenW(user_token, LOGON_WITH_PROFILE, nullptr, cmd.data(), 0, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return true;
}

void restart_explorer_safely(const std::function<void()>& while_stopped = nullptr) {
    UniqueHandle user_tok = capture_shell_primary_token();
    run_hidden_cmd(L"taskkill.exe /F /IM explorer.exe", 10000);
    Sleep(500);
    if (while_stopped) while_stopped();

    for (int i = 0; i < 6; ++i) {
        if (GetShellWindow() != nullptr) return;
        Sleep(250);
    }

    wchar_t win_dir[MAX_PATH]{};
    std::wstring exp_path = L"explorer.exe";
    if (GetWindowsDirectoryW(win_dir, MAX_PATH) > 0) {
        exp_path = std::wstring(win_dir) + L"\\explorer.exe";
    }
    if (!launch_non_elevated_with_token(user_tok.h, exp_path)) {
        ShellExecuteW(nullptr, L"open", exp_path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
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
            L"Restores Windows MPO, resets HAGS to off/default (1), clears AMD Large-Page VRAM/UMD & NVIDIA P-State overrides, and resets DXGI FSE flags.",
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
        },
        {
            14, L"fix_wifi_hotspot",
            L"Fix Wi-Fi Missing, Random Disconnects or Broken Mobile Hotspot",
            L"Use this if Wi-Fi disappears, drops randomly, or Windows Mobile Hotspot refuses to turn on.",
            L"Re-enables & starts WlanSvc, icssvc, Wcmsvc, Dhcp, NlaSvc & Netman, resets WLAN autoconfig, and restores NIC power defaults.",
            false
        },
        {
            15, L"fix_clock_time_sync",
            L"Fix Wrong System Clock, SSL Certificate Errors or Login Auth Failures",
            L"Use this if your clock drifts, HTTPS sites show date/SSL errors, or Riot/Steam/Discord fail to authenticate.",
            L"Sets W32Time to Automatic, starts it, configures time.windows.com, and forces an immediate NTP resync.",
            false
        },
        {
            16, L"fix_sleep_hibernate_power",
            L"Fix PC Won't Sleep, Instant Wake, Missing Power Plans or Hot Idle",
            L"Use this if your PC refuses to sleep, wakes immediately, lost power plans, or laptop battery drains fast.",
            L"Restores default Windows power schemes (powercfg /restoredefaultschemes) and activates the Balanced plan.",
            false
        },
        {
            17, L"fix_xbox_gamebar_capture",
            L"Fix Xbox Game Bar (Win+G), Background Clips & Screen Capture",
            L"Use this if Win+G Game Bar, background game recording, or Windows Graphics Capture stopped working.",
            L"Re-enables GameDVR, AppCaptureEnabled, GameBar policies, and restores BcastDVRUserService & CaptureService.",
            false
        },
        {
            18, L"fix_notifications_focus",
            L"Fix Missing Windows Notifications, Action Center or Calendar Flyout",
            L"Use this if toast notifications, Action Center, or the taskbar clock/calendar flyout stopped opening.",
            L"Clears DisableNotificationCenter & ToastEnabled restrictions and restores WpnService + WpnUserService.",
            false
        },
        {
            19, L"fix_onedrive_cloud",
            L"Fix OneDrive Sync Blocked, Sign-In Failure or Missing Cloud Files",
            L"Use this if OneDrive shows 'blocked by administrator' or stopped syncing after debloat tweaks.",
            L"Removes DisableFileSyncNGSC and OneDrive block policies and re-enables OneDrive file sync.",
            false
        },
        {
            20, L"fix_context_menu_explorer",
            L"Fix Broken Right-Click Context Menu or File Explorer Right-Click Crash",
            L"Use this if the Windows 11/classic right-click menu is glitching, missing options, or crashes Explorer.",
            L"Clears custom CLSID context-menu overrides and cleanly restarts explorer.exe.",
            false
        },
        {
            21, L"fix_webcam_mic_privacy",
            L"Fix Webcam or Microphone Blocked in Discord, OBS & In-Game Voice",
            L"Use this if your camera or mic is detected by Windows but apps receive no video or voice input.",
            L"Restores ConsentStore Allow permissions for webcam & microphone, re-enables FrameServer, and restarts AudioSrv.",
            false
        },
        {
            22, L"fix_memory_pagefile_crash",
            L"Fix Out-of-Memory Crashes, Heavy Stutter or Disabled Pagefile",
            L"Use this if games crash with Out-of-Memory errors or stutter heavily on 8-16 GB RAM after memory tweaks.",
            L"Re-enables Automatic Managed Pagefile, turns Memory Compression back on, and clears kernel paging overrides.",
            true
        },
        {
            23, L"fix_disk_storage_nvme",
            L"Fix Missing USB Drives, NVMe Stutters or Broken Disk Defrag/TRIM",
            L"Use this if external drives won't mount, SSD/NVMe pauses randomly, or drive optimization fails.",
            L"Re-enables ShellHWDetection, StorSvc, defragsvc & SysMain (Manual) and restores safe NTFS defaults.",
            true
        },
        {
            24, L"fix_vpn_firewall_lan",
            L"Fix VPN Won't Connect, LAN/SMB File Sharing or Localhost Blocked",
            L"Use this if WireGuard, OpenVPN, Cloudflare WARP, Tailscale, or local network sharing stopped working.",
            L"Re-enables & starts RasMan, SstpSvc, IKEEXT, PolicyAgent, BFE, mpssvc, LanmanWorkstation & LanmanServer.",
            false
        },
        {
            25, L"fix_remote_desktop_wmi",
            L"Fix Remote Desktop (RDP), WMI Errors or Broken Monitoring Overlays",
            L"Use this if MSI Afterburner, HWiNFO, RGB/fan software, or Remote Desktop throw WMI/service errors.",
            L"Re-enables & starts Winmgmt, EventLog, TermService & UmRdpService and runs winmgmt /salvagerepository.",
            false
        },
        {
            26, L"fix_mouse_keyboard_accel",
            L"Fix Weird Mouse Sensitivity, Pointer Curve or Keyboard Repeat Rate",
            L"Use this if mouse feel changed unexpectedly or keyboard repeat delay/rate feels wrong after input tweaks.",
            L"Restores stock Windows mouse speed/threshold/curves and resets keyboard repeat delay & speed defaults.",
            false
        },
        {
            27, L"fix_icon_thumbnail_cache",
            L"Fix Blank White App Icons, Broken Taskbar Icons or Thumbnail Cache",
            L"Use this if desktop/taskbar icons turned blank white or image/video thumbnails stay corrupted.",
            L"Stops explorer.exe, deletes corrupted IconCache & ThumbCache databases in LocalAppData, and restarts Explorer.",
            false
        },
        {
            28, L"fix_eac_battleye_anticheat",
            L"Fix Easy Anti-Cheat (EAC), BattlEye & Ricochet Launch Errors",
            L"Use this if Fortnite, Apex Legends, Rust, PUBG, or Call of Duty fail anti-cheat checks on launch.",
            L"Restores EasyAntiCheat, EasyAntiCheat_EOS & BEService to Manual, clears BCD test flags, and starts EventLog/CryptSvc/BFE.",
            true
        },
        {
            29, L"fix_steam_riot_epic_launchers",
            L"Fix Steam, Riot Client or Epic Launcher Won't Open / Black Library",
            L"Use this if Steam, Riot Client, or Epic Games Launcher hangs on login or shows a blank screen after app tweaks.",
            L"Restores .fwb.bak config backups (Discord/Riot/Epic), re-enables Steam WebHelper GPU acceleration, and clears stale HTML cache.",
            false
        },
        {
            30, L"fix_settings_devices",
            L"Fix Windows Settings -> Devices (Bluetooth & Devices) Crashing on Open",
            L"Use this if opening Devices or Bluetooth & devices in Windows Settings pops up and immediately closes.",
            L"Restores & starts DevicesFlowUserSvc, CDPUserSvc, ConsentUxUserSvc, BluetoothUserService, CDPSvc, DeviceAssociationService, DsmSvc & bthserv, and re-registers Settings.",
            true
        },
        {
            31, L"fix_dx12_framegen_amd",
            L"Fix Spider-Man / DX12 Frame Generation Low FPS (AMD FSR 3 / Anti-Lag / VRAM)",
            L"Use this if Marvel's Spider-Man: Miles Morales or DX12 games drop to ~29 FPS, max out VRAM/RAM, or fail to run AMD FSR 3 Frame Generation on RX 580 / Radeon.",
            L"Removes driver-forced Anti-Lag (KMD_DeLagEnabled), FlipQueueSize=1, StutterMode=0, AMD Large-Page VRAM/UMD overrides, restores MPO/DXGI swapchain, AMD services, Memory Compression, and cleans stale AMD shader cache.",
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
            restart_explorer_safely();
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
            for (const wchar_t* s : {L"wuauserv", L"BITS"}) {
                service_util::set_service_start_type(s, SERVICE_DEMAND_START, false);
                start_service_best_effort(s);
            }
            bool dism_timeout = false;
            bool dism_ok = run_hidden_cmd_ex(L"DISM.exe /Online /Cleanup-Image /RestoreHealth", 600000, dism_timeout);
            if (dism_timeout) {
                return {false, true, L"DISM RestoreHealth is still running past 10 min; skipped SFC to avoid CBS lock conflict. Reboot once DISM finishes."};
            }
            bool sfc_timeout = false;
            bool sfc_ok = run_hidden_cmd_ex(L"sfc.exe /scannow", 600000, sfc_timeout);
            return {dism_ok || sfc_ok, true,
                    std::wstring(L"System file repair finished (DISM: ") + (dism_ok ? L"OK" : L"Check CBS.log") +
                    L", SFC: " + (sfc_ok ? L"OK" : (sfc_timeout ? L"Timed out" : L"Check CBS.log")) + L"; reboot recommended)"};
        }
        case 9: { // GPU / MPO / HAGS / AMD & NVIDIA VRAM & Display reset
            reg::delete_value(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\Dwm", L"OverlayTestMode");
            reg::write_dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers", L"HwSchMode", 1);
            reg::delete_value(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers", L"TdrDelay");
            reg::delete_value(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers\\Scheduler", L"EnablePreemption");
            constexpr wchar_t kGcs[] = L"System\\GameConfigStore";
            for (const wchar_t* gv : {L"GameDVR_FSEBehaviorMode", L"GameDVR_HonorUserFSEBehaviorMode",
                                      L"GameDVR_DXGIHonorFSEWindowsCompatible", L"GameDVR_EFSEFeatureFlags"}) {
                reg::delete_value(HKEY_CURRENT_USER, kGcs, gv);
            }
            constexpr wchar_t kDispClass[] = L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}";
            for (int idx = 0; idx < 8; ++idx) {
                wchar_t sub[16]{};
                swprintf_s(sub, L"%04d", idx);
                std::wstring key = std::wstring(kDispClass) + L"\\" + sub;
                HKEY h = nullptr;
                if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key.c_str(), 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &h) != ERROR_SUCCESS) continue;
                RegCloseKey(h);
                for (const wchar_t* v : {
                        L"DisableDynamicPstate", L"RmGpsPsEnablePerCpuCoreDpc", L"RMHdcpKeyglobZero",
                        L"PP_SclkDeepSleepDisable", L"EnableAspmL0s", L"EnableAspmL1",
                        L"KMD_EnableInternalLargePage", L"DalAllowDirectMemoryAccessTrig",
                        L"PP_GfxOffControl", L"EnableVceSwClockGating", L"EnableUvdClockGating"}) {
                    reg::delete_value(HKEY_LOCAL_MACHINE, key.c_str(), v);
                }
                reg::delete_value(HKEY_LOCAL_MACHINE, key.c_str(), L"KMD_DeLagEnabled");
                if (reg::read_dword(HKEY_LOCAL_MACHINE, key.c_str(), L"StutterMode").has_value()) {
                    reg::write_dword(HKEY_LOCAL_MACHINE, key.c_str(), L"StutterMode", 2);
                }
                if (reg::read_dword(HKEY_LOCAL_MACHINE, key.c_str(), L"EnableUlps").has_value()) {
                    reg::write_dword(HKEY_LOCAL_MACHINE, key.c_str(), L"EnableUlps", 1);
                }
                std::wstring umd = key + L"\\UMD";
                for (const wchar_t* uv : {L"TFQ", L"SurfaceFormatReplacements", L"Tessellation_OPTION",
                                          L"Main3D", L"FlipQueueSize"}) {
                    reg::delete_value(HKEY_LOCAL_MACHINE, umd.c_str(), uv);
                }
            }
            return {true, true, L"Restored MPO, HAGS (default/off), DXGI FSE, and AMD/NVIDIA VRAM & driver defaults (reboot required)"};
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
            constexpr wchar_t kMpEng[]  = L"SOFTWARE\\Policies\\Microsoft\\Windows Defender\\MpEngine";
            reg::delete_value(HKEY_LOCAL_MACHINE, kDefPol, L"DisableAntiSpyware");
            reg::delete_value(HKEY_LOCAL_MACHINE, kDefPol, L"DisableAntiVirus");
            reg::delete_value(HKEY_LOCAL_MACHINE, kDefPol, L"DisableRealtimeMonitoring");
            reg::delete_value(HKEY_LOCAL_MACHINE, kRtPol, L"DisableRealtimeMonitoring");
            reg::delete_value(HKEY_LOCAL_MACHINE, kRtPol, L"DisableBehaviorMonitoring");
            reg::delete_value(HKEY_LOCAL_MACHINE, kRtPol, L"DisableOnAccessProtection");
            reg::delete_value(HKEY_LOCAL_MACHINE, kRtPol, L"DisableScanOnRealtimeEnable");
            reg::delete_value(HKEY_LOCAL_MACHINE, kRtPol, L"DisableIOAVProtection");
            reg::delete_value(HKEY_LOCAL_MACHINE, kMpEng, L"MpEnablePus");
            wchar_t sys_dir[MAX_PATH]{};
            std::wstring sh_path = (GetSystemDirectoryW(sys_dir, MAX_PATH) > 0)
                ? (std::wstring(sys_dir) + L"\\SecurityHealthSystray.exe")
                : L"C:\\Windows\\System32\\SecurityHealthSystray.exe";
            reg::write_string(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run",
                              L"SecurityHealth", sh_path);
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
        case 14: { // Wi-Fi & Mobile Hotspot
            int ok = 0;
            for (const wchar_t* s : {L"WlanSvc", L"Wcmsvc", L"Dhcp", L"NlaSvc", L"Netman"}) {
                if (service_util::set_service_start_type(s, SERVICE_AUTO_START, false).ok) {
                    start_service_best_effort(s);
                    ++ok;
                }
            }
            if (service_util::set_service_start_type(L"icssvc", SERVICE_DEMAND_START, false).ok) {
                start_service_best_effort(L"icssvc");
                ++ok;
            }
            run_hidden_cmd(L"netsh.exe wlan set autoconfig enabled=yes interface=*", 15000);
            run_hidden_ps(
                L"Get-NetAdapterPowerManagement -ErrorAction SilentlyContinue | "
                L"ForEach-Object { Enable-NetAdapterPowerManagement -Name $_.Name -ErrorAction SilentlyContinue }",
                20000);
            return {ok > 0, false, L"Restored " + std::to_wstring(ok) + L"/6 Wi-Fi & Mobile Hotspot services and reset WLAN autoconfig"};
        }
        case 15: { // Clock & Windows Time Sync
            service_util::set_service_start_type(L"W32Time", SERVICE_AUTO_START, false);
            run_hidden_cmd(L"w32tm.exe /register", 15000);
            start_service_best_effort(L"W32Time");
            run_hidden_cmd(L"w32tm.exe /config /manualpeerlist:\"time.windows.com,0x9\" /syncfromflags:manual /reliable:YES /update", 15000);
            bool synced = run_hidden_cmd(L"w32tm.exe /resync /force", 15000);
            return {true, false, synced
                ? L"Windows Time (W32Time) set to Automatic and clock resynced with time.windows.com"
                : L"Windows Time service restored; check internet connection if NTP resync timed out"};
        }
        case 16: { // Sleep, Hibernate & Default Power Plans
            bool ok = run_hidden_cmd(L"powercfg.exe /restoredefaultschemes", 20000);
            run_hidden_cmd(L"powercfg.exe /setactive 381b4222-f694-41f0-9685-ff5bb260df2e", 15000);
            run_hidden_cmd(L"powercfg.exe /hibernate on", 15000);
            return {ok, false, L"Restored stock Windows power plans, activated Balanced, and reset sleep/hibernate defaults"};
        }
        case 17: { // Xbox Game Bar & Screen Capture
            reg::write_dword(HKEY_CURRENT_USER, L"System\\GameConfigStore", L"GameDVR_Enabled", 1);
            reg::write_dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\GameDVR", L"AppCaptureEnabled", 1);
            reg::delete_value(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\GameDVR", L"AllowGameDVR");
            reg::write_dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\GameBar", L"UseNexusForGameBarEnabled", 1);
            reg::write_dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\GameBar", L"AutoGameModeEnabled", 1);
            restore_per_user_service_family(L"BcastDVRUserService", SERVICE_DEMAND_START);
            restore_per_user_service_family(L"CaptureService", SERVICE_DEMAND_START);
            return {true, false, L"Re-enabled Xbox Game Bar (Win+G), Game DVR policies, and screen capture services"};
        }
        case 18: { // Notifications & Action Center
            reg::delete_value(HKEY_CURRENT_USER, L"SOFTWARE\\Policies\\Microsoft\\Windows\\Explorer", L"DisableNotificationCenter");
            reg::delete_value(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\Explorer", L"DisableNotificationCenter");
            reg::write_dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\PushNotifications", L"ToastEnabled", 1);
            service_util::set_service_start_type(L"WpnService", SERVICE_AUTO_START, false);
            start_service_best_effort(L"WpnService");
            restore_per_user_service_family(L"WpnUserService", SERVICE_AUTO_START);
            return {true, false, L"Restored Windows Notifications, Action Center, and Push Notification services"};
        }
        case 19: { // OneDrive Sync & Policies
            constexpr wchar_t kOdPol[] = L"SOFTWARE\\Policies\\Microsoft\\Windows\\OneDrive";
            reg::delete_value(HKEY_LOCAL_MACHINE, kOdPol, L"DisableFileSyncNGSC");
            reg::delete_value(HKEY_LOCAL_MACHINE, kOdPol, L"DisableFileSync");
            reg::delete_value(HKEY_CURRENT_USER, L"Software\\Microsoft\\OneDrive", L"DisablePersonalSync");
            auto local = known_folder(FOLDERID_LocalAppData);
            if (!local.empty()) {
                auto od_exe = local / L"Microsoft" / L"OneDrive" / L"OneDrive.exe";
                std::error_code ec;
                if (std::filesystem::exists(od_exe, ec)) {
                    UniqueHandle user_tok = capture_shell_primary_token();
                    launch_non_elevated_with_token(user_tok.h, od_exe.wstring(), L"/background");
                }
            }
            return {true, false, L"Cleared OneDrive block policies and re-enabled cloud file sync"};
        }
        case 20: { // Right-Click Context Menu & Explorer Reset
            RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}");
            restart_explorer_safely();
            return {true, false, L"Reset Windows 11/Classic context menu overrides and restarted File Explorer"};
        }
        case 21: { // Webcam & Microphone Privacy Permissions
            constexpr wchar_t kCamKey[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\webcam";
            constexpr wchar_t kMicKey[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\microphone";
            reg::write_string(HKEY_CURRENT_USER, kCamKey, L"Value", L"Allow");
            reg::write_string(HKEY_CURRENT_USER, kMicKey, L"Value", L"Allow");
            reg::write_string(HKEY_LOCAL_MACHINE, kCamKey, L"Value", L"Allow");
            reg::write_string(HKEY_LOCAL_MACHINE, kMicKey, L"Value", L"Allow");
            service_util::set_service_start_type(L"FrameServer", SERVICE_DEMAND_START, false);
            service_util::set_service_start_type(L"stisvc", SERVICE_DEMAND_START, false);
            start_service_best_effort(L"FrameServer");
            restart_service_best_effort(L"AudioSrv");
            return {true, false, L"Allowed webcam & microphone app permissions, restored FrameServer, and restarted AudioSrv"};
        }
        case 22: { // Memory, Pagefile & Compression Recovery
            constexpr wchar_t kMemMgr[] = L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management";
            reg::delete_value(HKEY_LOCAL_MACHINE, kMemMgr, L"DisablePagingExecutive");
            reg::delete_value(HKEY_LOCAL_MACHINE, kMemMgr, L"LargeSystemCache");
            reg::delete_value(HKEY_LOCAL_MACHINE, L"SOFTWARE\\FuckWindowsBai", L"MemCompDisabled");
            run_hidden_ps(
                L"$cs = Get-CimInstance Win32_ComputerSystem -ErrorAction SilentlyContinue; "
                L"if($cs){ Set-CimInstance -InputObject $cs -Property @{AutomaticManagedPagefile=$true} -ErrorAction SilentlyContinue }; "
                L"Enable-MMAgent -MemoryCompression -ErrorAction SilentlyContinue",
                25000);
            return {true, true, L"Re-enabled Automatic Pagefile, Memory Compression, and default kernel paging (reboot required)"};
        }
        case 23: { // Disk, Storage, USB Mount & NVMe Defaults
            int ok = 0;
            for (const wchar_t* s : {L"ShellHWDetection", L"StorSvc", L"defragsvc", L"SysMain"}) {
                if (service_util::set_service_start_type(s, SERVICE_DEMAND_START, false).ok) {
                    start_service_best_effort(s);
                    ++ok;
                }
            }
            constexpr wchar_t kFs[] = L"SYSTEM\\CurrentControlSet\\Control\\FileSystem";
            reg::delete_value(HKEY_LOCAL_MACHINE, kFs, L"NtfsDisableLastAccessUpdate");
            reg::delete_value(HKEY_LOCAL_MACHINE, kFs, L"NtfsDisable8dot3NameCreation");
            return {ok > 0, true, L"Restored " + std::to_wstring(ok) + L"/4 storage services and default NTFS settings (reboot recommended)"};
        }
        case 24: { // VPN, Firewall & LAN/SMB File Sharing
            int ok = 0;
            for (const wchar_t* s : {L"BFE", L"mpssvc", L"LanmanWorkstation", L"LanmanServer"}) {
                if (service_util::set_service_start_type(s, SERVICE_AUTO_START, false).ok) {
                    start_service_best_effort(s);
                    ++ok;
                }
            }
            for (const wchar_t* s : {L"RasMan", L"SstpSvc", L"IKEEXT", L"PolicyAgent", L"FDResPub", L"fdPHost"}) {
                if (service_util::set_service_start_type(s, SERVICE_DEMAND_START, false).ok) {
                    start_service_best_effort(s);
                    ++ok;
                }
            }
            return {ok > 0, false, L"Re-enabled & started " + std::to_wstring(ok) + L"/10 VPN, Firewall, and LAN/SMB services"};
        }
        case 25: { // Remote Desktop (RDP) & WMI Repository Repair
            int ok = 0;
            for (const wchar_t* s : {L"EventLog", L"Winmgmt"}) {
                if (service_util::set_service_start_type(s, SERVICE_AUTO_START, false).ok) {
                    start_service_best_effort(s);
                    ++ok;
                }
            }
            for (const wchar_t* s : {L"TermService", L"UmRdpService"}) {
                if (service_util::set_service_start_type(s, SERVICE_DEMAND_START, false).ok) {
                    start_service_best_effort(s);
                    ++ok;
                }
            }
            run_hidden_cmd(L"winmgmt.exe /salvagerepository", 30000);
            return {ok > 0, false, L"Restored WMI & RDP services (" + std::to_wstring(ok) + L"/4) and ran WMI repository salvage"};
        }
        case 26: { // Mouse Sensitivity, Pointer Curve & Keyboard Defaults
            constexpr wchar_t kMouse[] = L"Control Panel\\Mouse";
            reg::write_string(HKEY_CURRENT_USER, kMouse, L"MouseSpeed", L"1");
            reg::write_string(HKEY_CURRENT_USER, kMouse, L"MouseThreshold1", L"6");
            reg::write_string(HKEY_CURRENT_USER, kMouse, L"MouseThreshold2", L"10");
            reg::write_string(HKEY_CURRENT_USER, kMouse, L"MouseSensitivity", L"10");
            const std::vector<BYTE> kStockX = {
                0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00, 0x15,0x6e,0x00,0x00,0x00,0x00,0x00,0x00,
                0x00,0x40,0x01,0x00,0x00,0x00,0x00,0x00, 0x29,0xdc,0x03,0x00,0x00,0x00,0x00,0x00,
                0x00,0x00,0x28,0x00,0x00,0x00,0x00,0x00
            };
            const std::vector<BYTE> kStockY = {
                0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00, 0xfd,0x11,0x01,0x00,0x00,0x00,0x00,0x00,
                0x00,0x24,0x04,0x00,0x00,0x00,0x00,0x00, 0x00,0xfc,0x12,0x00,0x00,0x00,0x00,0x00,
                0x00,0xc0,0xbb,0x01,0x00,0x00,0x00,0x00
            };
            reg::write_binary(HKEY_CURRENT_USER, kMouse, L"SmoothMouseXCurve", kStockX);
            reg::write_binary(HKEY_CURRENT_USER, kMouse, L"SmoothMouseYCurve", kStockY);
            reg::write_string(HKEY_CURRENT_USER, L"Control Panel\\Keyboard", L"KeyboardDelay", L"1");
            reg::write_string(HKEY_CURRENT_USER, L"Control Panel\\Keyboard", L"KeyboardSpeed", L"31");
            int mouse_params[3] = {6, 10, 1};
            SystemParametersInfoW(SPI_SETMOUSE, 0, mouse_params, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
            SystemParametersInfoW(SPI_SETMOUSESPEED, 0, reinterpret_cast<void*>(static_cast<UINT_PTR>(10)), SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
            return {true, false, L"Restored stock Windows mouse speed/precision curves and default keyboard repeat rates"};
        }
        case 27: { // Rebuild Icon & Thumbnail Cache
            size_t removed = 0;
            restart_explorer_safely([&] {
                auto local = known_folder(FOLDERID_LocalAppData);
                if (!local.empty()) {
                    std::error_code ec;
                    if (std::filesystem::remove(local / L"IconCache.db", ec)) ++removed;
                    auto exp_dir = local / L"Microsoft" / L"Windows" / L"Explorer";
                    if (std::filesystem::exists(exp_dir, ec)) {
                        for (const auto& entry : std::filesystem::directory_iterator(exp_dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
                            if (ec) break;
                            std::wstring fn = entry.path().filename().wstring();
                            if (logic::contains_ci_wide(fn, L"iconcache") || logic::contains_ci_wide(fn, L"thumbcache")) {
                                std::error_code rec;
                                if (std::filesystem::remove(entry.path(), rec)) ++removed;
                            }
                        }
                    }
                }
            });
            return {true, false, L"Cleared " + std::to_wstring(removed) + L" icon/thumbnail cache files and restarted Explorer cleanly"};
        }
        case 28: { // Easy Anti-Cheat (EAC), BattlEye & Ricochet Recovery
            int ok = 0;
            for (const wchar_t* s : {L"EasyAntiCheat", L"EasyAntiCheat_EOS", L"BEService"}) {
                if (service_util::set_service_start_type(s, SERVICE_DEMAND_START, false).ok) ++ok;
            }
            for (const wchar_t* s : {L"EventLog", L"CryptSvc", L"W32Time", L"BFE", L"mpssvc"}) {
                service_util::set_service_start_type(s, SERVICE_AUTO_START, false);
                start_service_best_effort(s);
            }
            run_hidden_cmd(L"bcdedit.exe /set testsigning off", 15000);
            run_hidden_cmd(L"bcdedit.exe /set nointegritychecks off", 15000);
            run_hidden_cmd(L"ipconfig.exe /flushdns", 10000);
            return {true, true, L"Restored EAC/BattlEye services (" + std::to_wstring(ok) + L" found), cleared BCD test flags & synced core services (reboot recommended)"};
        }
        case 29: { // Steam, Riot Client & Epic Launcher Recovery
            int fixed = 0;
            auto local = known_folder(FOLDERID_LocalAppData);
            auto roaming = known_folder(FOLDERID_RoamingAppData);

            auto restore_bak = [&](const std::filesystem::path& target) {
                std::filesystem::path bak = target;
                bak += L".fwb.bak";
                std::error_code ec;
                if (std::filesystem::exists(bak, ec)) {
                    std::filesystem::copy_file(bak, target, std::filesystem::copy_options::overwrite_existing, ec);
                    if (!ec) ++fixed;
                }
            };

            if (!roaming.empty()) restore_bak(roaming / L"discord" / L"settings.json");
            if (!local.empty()) {
                restore_bak(local / L"Riot Games" / L"Riot Client" / L"Config" / L"RiotClientSettings.yaml");
                restore_bak(local / L"EpicGamesLauncher" / L"Saved" / L"Config" / L"WindowsEditor" / L"GameUserSettings.ini");
                auto steam_cache = local / L"Steam" / L"htmlcache";
                std::error_code ec;
                if (std::filesystem::exists(steam_cache, ec)) {
                    std::filesystem::remove_all(steam_cache, ec);
                    ++fixed;
                }
            }
            HKEY raw = nullptr;
            if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", 0, KEY_SET_VALUE, &raw) == ERROR_SUCCESS) {
                RegCloseKey(raw);
                reg::write_dword(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"GPUAccelWebViewsV3", 1);
                reg::write_dword(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"H264HWAccel", 1);
                ++fixed;
            }
            return {true, false, L"Restored launcher configs/GPU acceleration and cleared Steam HTML cache (" + std::to_wstring(fixed) + L" actions)"};
        }
        case 30: { // Windows Settings -> Devices / Bluetooth & Devices crash recovery
            // 1. Restore per-user service templates and active _xxxxx user instances required by Settings -> Devices
            restore_per_user_service_family(L"DevicesFlowUserSvc", SERVICE_DEMAND_START);
            restore_per_user_service_family(L"CDPUserSvc", SERVICE_AUTO_START);
            restore_per_user_service_family(L"ConsentUxUserSvc", SERVICE_DEMAND_START);
            restore_per_user_service_family(L"BluetoothUserService", SERVICE_DEMAND_START);

            // 2. Restore and start core system device broker services
            int ok = 0;
            for (const wchar_t* s : {L"CDPSvc", L"ShellHWDetection"}) {
                if (service_util::set_service_start_type(s, SERVICE_AUTO_START, false).ok) {
                    start_service_best_effort(s);
                    ++ok;
                }
            }
            for (const wchar_t* s : {L"DeviceAssociationService", L"DsmSvc", L"DeviceInstall", L"bthserv"}) {
                if (service_util::set_service_start_type(s, SERVICE_DEMAND_START, false).ok) {
                    start_service_best_effort(s);
                    ++ok;
                }
            }

            // 3. Clear any SettingsPageVisibility policy restrictions and re-register Settings app
            reg::delete_value(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\Explorer", L"SettingsPageVisibility");
            reg::delete_value(HKEY_CURRENT_USER,  L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\Explorer", L"SettingsPageVisibility");
            run_hidden_ps(
                L"Get-AppxPackage windows.immersivecontrolpanel -ErrorAction SilentlyContinue | ForEach-Object { "
                L"  Add-AppxPackage -DisableDevelopmentMode -Register ($_.InstallLocation + '\\AppXManifest.xml') -ErrorAction SilentlyContinue "
                L"}",
                25000);
            return {true, true, L"Restored Settings -> Devices services (" + std::to_wstring(ok) +
                                L"/6 core + per-user hosts) and re-registered Settings (reboot if Devices still needs a session refresh)"};
        }
        case 31: { // Dedicated Spider-Man: Miles Morales / AMD RX 580 DX12 FSR 3 Frame Generation Recovery
            // 1. Restore Windows MPO, DX12 Independent Flip & GameConfigStore swapchain defaults
            reg::delete_value(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\Dwm", L"OverlayTestMode");
            reg::write_dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers", L"HwSchMode", 1);
            reg::delete_value(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers", L"TdrDelay");
            constexpr wchar_t kGcs[] = L"System\\GameConfigStore";
            for (const wchar_t* gv : {L"GameDVR_FSEBehaviorMode", L"GameDVR_HonorUserFSEBehaviorMode",
                                      L"GameDVR_DXGIHonorFSEWindowsCompatible", L"GameDVR_EFSEFeatureFlags"}) {
                reg::delete_value(HKEY_CURRENT_USER, kGcs, gv);
            }

            // 2. Remove AMD Anti-Lag (KMD_DeLagEnabled), FlipQueueSize=1, StutterMode=0, Large-Page VRAM & UMD overrides
            constexpr wchar_t kDispClass[] = L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}";
            const BYTE kCacheOpt[2] = {0x31, 0x00};
            for (int idx = 0; idx < 8; ++idx) {
                wchar_t sub[16]{};
                swprintf_s(sub, L"%04d", idx);
                std::wstring key = std::wstring(kDispClass) + L"\\" + sub;
                HKEY h = nullptr;
                if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key.c_str(), 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &h) != ERROR_SUCCESS) continue;
                RegCloseKey(h);

                for (const wchar_t* v : {
                        L"KMD_DeLagEnabled", L"KMD_EnableInternalLargePage",
                        L"PP_SclkDeepSleepDisable", L"EnableAspmL0s", L"EnableAspmL1",
                        L"DalAllowDirectMemoryAccessTrig", L"PP_GfxOffControl",
                        L"EnableVceSwClockGating", L"EnableUvdClockGating",
                        L"DisableDMACopy", L"DisableBlockWrite"}) {
                    reg::delete_value(HKEY_LOCAL_MACHINE, key.c_str(), v);
                }
                if (reg::read_dword(HKEY_LOCAL_MACHINE, key.c_str(), L"StutterMode").has_value()) {
                    reg::write_dword(HKEY_LOCAL_MACHINE, key.c_str(), L"StutterMode", 2);
                }
                if (reg::read_dword(HKEY_LOCAL_MACHINE, key.c_str(), L"EnableUlps").has_value()) {
                    reg::write_dword(HKEY_LOCAL_MACHINE, key.c_str(), L"EnableUlps", 1);
                }
                if (reg::read_string(HKEY_LOCAL_MACHINE, key.c_str(), L"EnableUlps_NA").has_value()) {
                    reg::write_string(HKEY_LOCAL_MACHINE, key.c_str(), L"EnableUlps_NA", L"1");
                }
                std::wstring umd = key + L"\\UMD";
                for (const wchar_t* uv : {L"FlipQueueSize", L"TFQ", L"SurfaceFormatReplacements",
                                          L"Tessellation_OPTION", L"Main3D"}) {
                    reg::delete_value(HKEY_LOCAL_MACHINE, umd.c_str(), uv);
                }
                HKEY uh = nullptr;
                if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, umd.c_str(), 0, KEY_SET_VALUE, &uh) == ERROR_SUCCESS) {
                    RegSetValueExW(uh, L"ShaderCache", 0, REG_BINARY, kCacheOpt, 2);
                    RegCloseKey(uh);
                }
            }

            // 3. Ensure AMD External Events Utility & Crash Defender are enabled (required for AMD frame pacing)
            for (const wchar_t* svc : {L"AMD External Events Utility", L"AMD Crash Defender Service"}) {
                if (service_util::query_service_start_type(svc).has_value()) {
                    service_util::set_service_start_type(svc, SERVICE_AUTO_START, false);
                    start_service_best_effort(svc);
                }
            }

            // 4. Restore Windows Memory Compression & Automatic Pagefile so high DX12 RAM usage doesn't stall VRAM
            constexpr wchar_t kMemMgr[] = L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management";
            reg::delete_value(HKEY_LOCAL_MACHINE, kMemMgr, L"DisablePagingExecutive");
            reg::delete_value(HKEY_LOCAL_MACHINE, kMemMgr, L"LargeSystemCache");
            reg::delete_value(HKEY_LOCAL_MACHINE, L"SOFTWARE\\FuckWindowsBai", L"MemCompDisabled");
            run_hidden_ps(
                L"$cs = Get-CimInstance Win32_ComputerSystem -ErrorAction SilentlyContinue; "
                L"if($cs){ Set-CimInstance -InputObject $cs -Property @{AutomaticManagedPagefile=$true} -ErrorAction SilentlyContinue }; "
                L"Enable-MMAgent -MemoryCompression -ErrorAction SilentlyContinue",
                25000);

            // 5. Clear stale AMD & DirectX shader caches so Spider-Man rebuilds fresh FSR 3 pipelines
            auto cleaned = clean_gpu_shader_caches_and_dumps();
            return {true, true, L"Fixed AMD FSR 3 Frame Gen & DX12 VRAM defaults (Anti-Lag/FlipQueue/LargePage cleared, Memory Compression ON, " +
                                cleaned.message + L") - Reboot required"};
        }
        default:
            return {false, false, L"Unknown troubleshooter action"};
    }
}

} // namespace maxopt
