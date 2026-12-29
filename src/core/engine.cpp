#include "core/engine.hpp"
#include "core/version.hpp"
#include "core/win_raii.hpp"
#include "core/pure_logic.hpp"
#include <shlobj.h>
#include <filesystem>
#include <algorithm>
#include <fstream>
#include <sstream>
#include "tweaks/power_tweak.hpp"
#include "tweaks/msi_tweak.hpp"
#include "tweaks/affinity_tweak.hpp"
#include "tweaks/mmcss_tweak.hpp"
#include "tweaks/nic_tweak.hpp"
#include "tweaks/tcp_qos_tweak.hpp"
#include "tweaks/dns_rsc_tweak.hpp"
#include "tweaks/dns_bench_tweak.hpp"
#include "tweaks/net_reset_tweak.hpp"
#include "tweaks/gpu_input_tweak.hpp"
#include "tweaks/gpu_vendor_tweak.hpp"
#include "tweaks/usb_audio_tweak.hpp"
#include "tweaks/service_tweak.hpp"
#include "tweaks/task_tweak.hpp"
#include "tweaks/defender_tweak.hpp"
#include "tweaks/update_tweak.hpp"
#include "tweaks/shell_tweak.hpp"
#include "tweaks/visual_edge_tweak.hpp"
#include "tweaks/explorer_tweak.hpp"
#include "tweaks/appx_tweak.hpp"
#include "tweaks/store_remove_tweak.hpp"
#include "tweaks/av_bloat_tweak.hpp"
#include "tweaks/daily_apps_tweak.hpp"
#include "tweaks/svchost_tweak.hpp"
#include "tweaks/memory_tweak.hpp"
#include "tweaks/storage_tweak.hpp"
#include "tweaks/cleanup_tweak.hpp"
#include "tweaks/kernel_io_tweak.hpp"
#include "tweaks/ifeo_timer_tweak.hpp"
#include "tweaks/modern_gaming_tweak.hpp"
#include "tweaks/bcd_tweak.hpp"
#include "tweaks/cpu_mitigation_tweak.hpp"
#include "tweaks/audio_tweak.hpp"
#include "tweaks/privacy_ads_tweak.hpp"
#include "tweaks/wer_etw_tweak.hpp"
#include "tweaks/mem_comp_tweak.hpp"
#include "tweaks/net_advanced_tweak.hpp"
#include "tweaks/cpu_deep_tweak.hpp"
#include "tweaks/responsiveness_tweak.hpp"
#include "tweaks/net_deep_tweak.hpp"
#include "tweaks/storage_io_tweak.hpp"
#include "tweaks/visual_perf_tweak.hpp"
#include "tweaks/process_strip_tweak.hpp"

#include <tlhelp32.h>

namespace maxopt {

int OptimizerEngine::query_process_count() {
    UniqueHandle snap(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (!snap) return 0;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    int count = 0;
    if (Process32FirstW(snap.h, &pe)) {
        do { ++count; } while (Process32NextW(snap.h, &pe));
    }
    return count;
}

OptimizerEngine::OptimizerEngine() {
    sys_info_ = query_system_summary();

    auto add_tweak = [&](std::unique_ptr<ITweak> tw) {
        if (logic::should_show_gpu_tweak(static_cast<int>(tw->gpu_vendor()),
                                         sys_info_.has_nvidia_gpu,
                                         sys_info_.has_amd_gpu)) {
            tweaks_.push_back(std::move(tw));
        }
    };

    // 1. CPU, Power & Kernel
    add_tweak(std::make_unique<PowerPlanTweak>());
    add_tweak(std::make_unique<CpuPowerDeepTweak>());
    add_tweak(std::make_unique<MmcssTweak>());
    add_tweak(std::make_unique<KernelIoTweak>());
    add_tweak(std::make_unique<TimerLatencyTweak>());
    add_tweak(std::make_unique<BcdTimerTweak>());
    add_tweak(std::make_unique<GamePriorityIfeoTweak>());
    add_tweak(std::make_unique<CpuMitigationsTweak>());
    add_tweak(std::make_unique<CpuIdleDisableTweak>());
    add_tweak(std::make_unique<VbsHvciDisableTweak>());

    // 2. GPU, Audio & Input (Vendor-filtered: NVIDIA-only or AMD-only based on live GPU)
    add_tweak(std::make_unique<MsiInterruptTweak>());
    add_tweak(std::make_unique<InterruptAffinityTweak>());
    add_tweak(std::make_unique<GpuLatencyTweak>());
    add_tweak(std::make_unique<GpuHagsTweak>());
    add_tweak(std::make_unique<DirectXWindowedVrrTweak>());
    add_tweak(std::make_unique<NvidiaGpuTweak>());
    add_tweak(std::make_unique<NvidiaDriverLatencyTweak>());
    add_tweak(std::make_unique<NvidiaDeepDriverTweak>());
    add_tweak(std::make_unique<AmdGpuTweak>());
    add_tweak(std::make_unique<AmdDriverLatencyTweak>());
    add_tweak(std::make_unique<AmdDeepDriverTweak>());
    add_tweak(std::make_unique<InputLatencyTweak>());
    add_tweak(std::make_unique<WinResponsivenessTweak>());
    add_tweak(std::make_unique<UsbPowerLatencyTweak>());
    add_tweak(std::make_unique<AudioLatencyTweak>());

    // 3. Network & Latency
    add_tweak(std::make_unique<NicLatencyTweak>());
    add_tweak(std::make_unique<TcpModernCongestionTweak>());
    add_tweak(std::make_unique<TcpQosTweak>());
    add_tweak(std::make_unique<NetworkRscLsoTweak>());
    add_tweak(std::make_unique<NetworkRssTuningTweak>());
    add_tweak(std::make_unique<NetworkDeepStackTweak>());
    add_tweak(std::make_unique<DnsBenchmarkTweak>());
    add_tweak(std::make_unique<NetworkStackResetTweak>());

    // 4. Memory & Storage
    add_tweak(std::make_unique<SvchostConsolidationTweak>());
    add_tweak(std::make_unique<StandbyPurgeTweak>());
    add_tweak(std::make_unique<StorageTrimHibernationTweak>());
    add_tweak(std::make_unique<FastStartupDisableTweak>());
    add_tweak(std::make_unique<StorageIoLatencyTweak>());
    add_tweak(std::make_unique<TempCacheCleanupTweak>());
    add_tweak(std::make_unique<MemoryCompressionTweak>());

    // 5. MS Apps & Shell Debloat
    add_tweak(std::make_unique<SafeAppxDebloatTweak>(
        L"appx_consumer",
        L"Debloat Microsoft Consumer, News, Office & Teams Apps",
        L"Removes & deprovisions Clipchamp, Bing News/Weather/Search, Solitaire, Feedback Hub, Tips, People, OfficeHub, Todos, Teams, Maps, Skype & Family.",
        L"Removes 18 preinstalled consumer Microsoft Store apps for all users and deprovisions them so Windows Updates do not reinstall them. Strictly protects Microsoft Store, WebView2, VCLibs, UI.Xaml, and Gaming Services.",
        L"Removes and deprovisions 18 preinstalled consumer apps immediately (Clipchamp, Bing News/Weather/Search, Solitaire, Feedback Hub, Tips, People, OfficeHub, Todos, Power Automate, Quick Assist, Maps, Skype, Mixed Reality, Family, Teams) so Windows Updates will not silently bring them back. Frees disk space and stops background Store app updates.",
        L"Because AppX packages are uninstalled from disk, clicking Revert does not re-download them automatically. You can reinstall any individual app anytime for free from Microsoft Store.",
        L"100% Vanguard-Safe. Strictly protects Microsoft Store, WebView2, VCLibs, UI.Xaml, and Gaming Services. Zero impact on VALORANT, Steam, or Riot Client.",
        std::vector<std::wstring>{
            L"Clipchamp.Clipchamp", L"Microsoft.BingNews", L"Microsoft.BingWeather", L"Microsoft.BingSearch",
            L"Microsoft.MicrosoftSolitaireCollection", L"Microsoft.WindowsFeedbackHub", L"Microsoft.Getstarted",
            L"Microsoft.People", L"Microsoft.549981C3F5F10", L"Microsoft.MicrosoftOfficeHub",
            L"Microsoft.Todos", L"Microsoft.PowerAutomateDesktop", L"Microsoft.QuickAssist",
            L"Microsoft.WindowsMaps", L"Microsoft.SkypeApp", L"Microsoft.MixedReality.Portal",
            L"MicrosoftCorporationII.MicrosoftFamily", L"MicrosoftTeams"
        }
    ));
    add_tweak(std::make_unique<ShellDebloatTweak>());
    add_tweak(std::make_unique<WindowsRecallAiDisableTweak>());
    add_tweak(std::make_unique<BackgroundAppsDisableTweak>());
    add_tweak(std::make_unique<EdgeOneDriveVisualTweak>());
    add_tweak(std::make_unique<VisualPerfPresetTweak>());
    add_tweak(std::make_unique<PrivacyAdsTweak>());
    add_tweak(std::make_unique<ExplorerSnappinessTweak>());
    add_tweak(std::make_unique<SafeAppxDebloatTweak>(
        L"appx_xbox_media",
        L"Debloat Xbox Game Bar Overlay, Phone Link & Media Apps",
        L"Removes Xbox GamingOverlay, SpeechToText, Phone Link (YourPhone), Groove/Zune Music & Video, and Sound Recorder. Keeps Store & Xbox sign-in intact.",
        L"Removes 6 background-heavy Microsoft overlay and media packages (XboxGamingOverlay, XboxSpeechToTextOverlay, YourPhone, ZuneMusic, ZuneVideo, WindowsSoundRecorder) not needed for VALORANT or Steam games.",
        L"Removes Xbox Game Bar overlay, Speech-to-Text overlay, Phone Link (YourPhone), Zune/Groove Music & Video, and Sound Recorder immediately, cutting hidden overlay hooks and background processes. Note: Win+G Xbox Game Bar overlay and Phone Link will stop working.",
        L"Removed packages can be reinstalled individually from Microsoft Store at any time (search Xbox Game Bar or Phone Link).",
        L"100% Vanguard-Safe (Optional). Leaves Microsoft Store, Xbox Identity Provider, and Gaming Services untouched. Skip if you use Xbox Party Chat or Phone Link.",
        std::vector<std::wstring>{
            L"Microsoft.XboxGamingOverlay", L"Microsoft.XboxSpeechToTextOverlay",
            L"Microsoft.YourPhone", L"Microsoft.ZuneMusic",
            L"Microsoft.ZuneVideo", L"Microsoft.WindowsSoundRecorder"
        },
        true
    ));
    add_tweak(std::make_unique<StoreGamingRemoveTweak>());
    add_tweak(std::make_unique<BloatwareAvRemoverTweak>());

    // 6. Services & Tasks (Strictly Vanguard-Safe)
    add_tweak(std::make_unique<ServiceDebloatTweak>(
        L"svc_telemetry",
        L"Disable Telemetry & Diagnostic Services",
        L"Disables DiagTrack, dmwappushservice, MapsBroker, WerSvc, RetailDemo, and Fax. Vanguard (vgc/vgk), Defender, and Store are locked safe.",
        L"Stops and disables 6 telemetry/diagnostic services via Service Control Manager: DiagTrack, dmwappushservice, MapsBroker, WerSvc, RetailDemo, and Fax.",
        L"Stops and disables DiagTrack, dmwappushservice, MapsBroker, WerSvc, RetailDemo, and Fax immediately (automatically uses elevated registry ownership if Windows denies SCM access). Cuts constant telemetry uploads and background wake-ups.",
        L"Restores each service to its original startup type saved in your snapshot (Automatic or Manual). Reboot if any service required registry fallback.",
        L"100% Vanguard-Safe. Hardcoded blocklist protects vgc, vgk, EventLog, BFE, Defender, CryptSvc, Dhcp, Dnscache, NlaSvc, AppXSvc, and GamingServices.",
        std::vector<std::wstring>{L"DiagTrack", L"dmwappushservice", L"MapsBroker", L"WerSvc", L"RetailDemo", L"Fax"}
    ));
    add_tweak(std::make_unique<ServiceDebloatTweak>(
        L"svc_deep_safe",
        L"Deep Non-Gaming Windows Services Strip (16 Services)",
        L"Disables Diagnostic Policy/System/Service Hosts (DPS/Wdi*), PCA, Geolocation, SmartCard, Phone, Wallet, RemoteRegistry, and WMP Network.",
        L"Stops and disables 16 background services commonly stripped in custom gaming OS builds: DPS, WdiServiceHost, WdiSystemHost, PcaSvc, TrkWks, lfsvc, PhoneSvc, SCardSvr, ScDeviceEnum, SCPolicySvc, WalletService, SEMgrSvc, WMPNetworkSvc, wisvc, RemoteRegistry, and TabletInputService.",
        L"Stops and disables 16 non-gaming Windows services (DPS, WdiServiceHost, WdiSystemHost, PcaSvc, TrkWks, lfsvc, PhoneSvc, SmartCard, Wallet, WMPNetworkSvc, wisvc, RemoteRegistry, TabletInputService) using elevated ownership fallback if any service denies SCM access. Drops 10-16 idle service hosts and stops random diagnostic CPU spikes.",
        L"Restores original startup types on all 16 services from your snapshot. Reboot to restart any Automatic services cleanly.",
        L"100% Vanguard-Safe. Never touches networking, audio, Store, Defender, or anti-cheat dependencies. Note: disables Windows Troubleshooter auto-diagnostics and SmartCard/Touch keyboard daemons.",
        std::vector<std::wstring>{
            L"DPS", L"WdiServiceHost", L"WdiSystemHost", L"PcaSvc", L"TrkWks", L"lfsvc",
            L"PhoneSvc", L"SCardSvr", L"ScDeviceEnum", L"SCPolicySvc", L"WalletService",
            L"SEMgrSvc", L"WMPNetworkSvc", L"wisvc", L"RemoteRegistry", L"TabletInputService"
        }
    ));
    add_tweak(std::make_unique<CustomOsProcessStripTweak>());
    add_tweak(std::make_unique<WerEtwAutoLoggerTweak>());
    add_tweak(std::make_unique<ServiceDebloatTweak>(
        L"svc_sysmain",
        L"Disable SysMain (NVMe / SATA SSD Setup)",
        L"Stops background disk preloading on SSDs to avoid random background I/O spikes during matches.",
        L"Stops and disables SysMain (Superfetch), which preloads apps into RAM in the background. Unnecessary on NVMe/SATA SSDs.",
        L"Stops and disables SysMain (Superfetch) immediately, stopping Windows from constantly preloading apps into RAM and reading your SSD in the background during matches. Reduces random background disk I/O spikes.",
        L"Restores SysMain back to its original Automatic startup type from your snapshot.",
        L"100% Vanguard-Safe. Recommended for NVMe and SATA SSD systems; if Windows boots from an older mechanical spinning HDD, leave SysMain enabled for faster app launches.",
        std::vector<std::wstring>{L"SysMain"}
    ));
    add_tweak(std::make_unique<ServiceDebloatTweak>(
        L"svc_wsearch",
        L"Disable Windows Search Indexer (WSearch)",
        L"Stops continuous background file indexing (SearchIndexer.exe) to save RAM, disk I/O, and background processes.",
        L"Stops and disables WSearch, removing SearchIndexer.exe and its filter/protocol host processes from running in the background.",
        L"Stops and disables Windows Search (WSearch), removing SearchIndexer.exe and its protocol/filter host processes from RAM and stopping background disk indexing. Trade-off: searching inside file contents in File Explorer becomes slower (Start Menu app launching still works).",
        L"Re-enables WSearch back to Automatic startup so File Explorer resumes fast indexed file searches.",
        L"100% Vanguard-Safe. Ideal on gaming rigs where you rarely search inside thousands of documents.",
        std::vector<std::wstring>{L"WSearch"}
    ));
    add_tweak(std::make_unique<TelemetryTasksTweak>());
    add_tweak(std::make_unique<ServiceDebloatTweak>(
        L"svc_xbox",
        L"Disable Xbox Live & Accessory Services (Non-Xbox Gaming PC)",
        L"Disables XblAuthManager, XblGameSave, XboxNetApiSvc, and XboxGipSvc if you only play VALORANT/Steam. Skipped by Apply All.",
        L"Stops and disables 4 Xbox background services that sit idle on PCs not using Xbox Game Pass or Xbox Party Chat.",
        L"Stops and disables 4 idle Xbox background services (XblAuthManager, XblGameSave, XboxNetApiSvc, XboxGipSvc) immediately. Trade-off: Xbox PC App sign-in, Game Pass cloud saves, and Xbox Wireless Adapter audio will not work while disabled.",
        L"Restores all 4 Xbox services back to their original startup types from your snapshot so Xbox Game Pass and accessories work normally again.",
        L"100% Vanguard-Safe (Optional). Safe if you only play VALORANT, Steam, or Epic Games; skip if you use Xbox Game Pass PC.",
        std::vector<std::wstring>{L"XblAuthManager", L"XblGameSave", L"XboxNetApiSvc", L"XboxGipSvc"},
        true
    ));
    add_tweak(std::make_unique<ServiceDebloatTweak>(
        L"svc_spooler",
        L"Disable Print Spooler (No-Printer Gaming PC)",
        L"Stops spoolsv.exe if you do not print from this PC. Skipped by Apply All; toggle manually if desired.",
        L"Stops and disables the Windows Print Spooler service (Spooler / spoolsv.exe).",
        L"Stops and disables the Windows Print Spooler service (spoolsv.exe) immediately, freeing a persistent background process and attack surface. Trade-off: local/network printing and Microsoft Print to PDF stop working while disabled.",
        L"Restores Print Spooler back to Automatic startup so printing and Print to PDF work again immediately after starting the service or rebooting.",
        L"100% Vanguard-Safe (Optional). Only apply on gaming PCs that never print.",
        std::vector<std::wstring>{L"Spooler"},
        true
    ));
    add_tweak(std::make_unique<ServiceDebloatTweak>(
        L"svc_bt_bio",
        L"Disable Bluetooth & Biometrics (Wired Desktop PC)",
        L"Stops bthserv and WbioSrvc if you use wired peripherals and no fingerprint/Face unlock. Skipped by Apply All.",
        L"Stops and disables Bluetooth Support Service (bthserv) and Windows Biometric Service (WbioSrvc).",
        L"Stops and disables Bluetooth Support Service (bthserv) and Windows Biometric Service (WbioSrvc) using elevated registry ownership if needed. Trade-off: Bluetooth headsets/controllers and fingerprint/Face unlock will stop working while applied.",
        L"Restores bthserv and WbioSrvc back to their snapshot startup types (reboot recommended to reinitialize Bluetooth/biometrics).",
        L"100% Vanguard-Safe (Optional). For wired desktop gaming setups only; skip on laptops or if you use Bluetooth peripherals or Windows Hello.",
        std::vector<std::wstring>{L"bthserv", L"WbioSrvc"},
        true
    ));

    // 7. Defender & Updates
    add_tweak(std::make_unique<DefenderLowCpuTweak>());
    add_tweak(std::make_unique<DefenderDisableRemoveTweak>());
    add_tweak(std::make_unique<WindowsUpdateDisablerTweak>());

    // 8. Daily Apps (Discord, Steam, Chromium Browsers, Spotify, Riot/Epic, App Caches)
    add_tweak(std::make_unique<DiscordGamingTweak>());
    add_tweak(std::make_unique<SteamLowRamTweak>());
    add_tweak(std::make_unique<ChromiumBrowserDebloatTweak>());
    add_tweak(std::make_unique<SpotifyLightTweak>());
    add_tweak(std::make_unique<LauncherCleanExitTweak>());
    add_tweak(std::make_unique<DailyAppCacheCleanerTweak>());

    views_.resize(tweaks_.size());
    for (size_t i = 0; i < tweaks_.size(); ++i) {
        views_[i].index = i;
        views_[i].id = tweaks_[i]->id();
        views_[i].name = tweaks_[i]->name();
        views_[i].description = tweaks_[i]->description();
        views_[i].what_it_does = tweaks_[i]->what_it_does();
        views_[i].on_enable_info = tweaks_[i]->on_enable_info();
        views_[i].on_disable_info = tweaks_[i]->on_disable_info();
        views_[i].safety_note = tweaks_[i]->safety_note();
        views_[i].category = tweaks_[i]->category();
        views_[i].requires_reboot = tweaks_[i]->requires_reboot();
        views_[i].is_optional = tweaks_[i]->is_optional();
    }
    proc_count_ = query_process_count();
    load_baseline_ids();
}

void OptimizerEngine::inspect_all() {
    std::vector<std::pair<TweakState, std::wstring>> results(tweaks_.size());
    for (size_t i = 0; i < tweaks_.size(); ++i) {
        std::wstring detail;
        TweakState st = tweaks_[i]->inspect(detail);
        results[i] = {st, std::move(detail)};
    }
    StartupManager scanned_startup;
    scanned_startup.scan();
    int pc = query_process_count();
    SystemSummary scanned_sys = query_system_summary();
    bool logon_guard = ScheduledTaskManager::is_auto_reapply_task_enabled();
    bool weekly_clean = ScheduledTaskManager::is_weekly_cleanup_task_enabled();

    std::lock_guard lock(mtx_);
    for (size_t i = 0; i < views_.size(); ++i) {
        views_[i].state = results[i].first;
        views_[i].detail = std::move(results[i].second);
    }
    startup_ = std::move(scanned_startup);
    proc_count_ = pc;
    sys_info_ = std::move(scanned_sys);
    ram_history_.push_back(static_cast<float>(sys_info_.ram_load_pct));
    if (ram_history_.size() > 32) ram_history_.erase(ram_history_.begin());
    auto_reapply_logon_ = logon_guard;
    weekly_cleanup_ = weekly_clean;
    recompute_drift_locked();
}

std::vector<TweakView> OptimizerEngine::snapshot_views() const {
    std::lock_guard lock(mtx_);
    return views_;
}

std::vector<uint8_t> OptimizerEngine::snapshot_tweak_applied_flags() const {
    std::lock_guard lock(mtx_);
    std::vector<uint8_t> flags;
    flags.reserve(views_.size());
    for (const auto& tv : views_) {
        flags.push_back((tv.state == TweakState::Applied || tv.state == TweakState::RebootNeeded) ? 1u : 0u);
    }
    return flags;
}

size_t OptimizerEngine::troubleshooter_count() const {
    std::lock_guard lock(mtx_);
    return troubleshooter_.items().size();
}

size_t OptimizerEngine::startup_count() const {
    std::lock_guard lock(mtx_);
    return startup_.count();
}

size_t OptimizerEngine::appx_count() const {
    std::lock_guard lock(mtx_);
    return appx_browser_.count();
}

size_t OptimizerEngine::task_count() const {
    std::lock_guard lock(mtx_);
    return task_mgr_.count();
}

size_t OptimizerEngine::game_count() const {
    std::lock_guard lock(mtx_);
    return game_scanner_.count();
}

std::wstring OptimizerEngine::last_log() const {
    std::lock_guard lock(mtx_);
    return last_log_;
}

void OptimizerEngine::set_log(const std::wstring& msg) {
    {
        std::lock_guard lock(mtx_);
        last_log_ = msg;
    }
    log_.append(msg);
}

int OptimizerEngine::live_process_count() const {
    std::lock_guard lock(mtx_);
    return proc_count_;
}

TweakResult OptimizerEngine::create_snapshot() {
    std::wstring rp_status;
    snap_.create_restore_point(L"FuckWindowsBai Pre-Optimization", rp_status);
    std::wstring path;
    snap_.save_to_disk(path);
    {
        std::lock_guard lock(mtx_);
        backup_created_ = true;
    }
    std::wstring msg = rp_status + L" | JSON: " + path;
    set_log(msg);
    return {true, false, msg};
}

namespace {
std::filesystem::path app_data_root() {
    wchar_t* prog_data = nullptr;
    std::filesystem::path base;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_ProgramData, 0, nullptr, &prog_data)) && prog_data) {
        base = std::filesystem::path(prog_data) / L"FuckWindowsBai";
        CoTaskMemFree(prog_data);
    } else {
        base = std::filesystem::current_path();
    }
    std::error_code ec;
    std::filesystem::create_directories(base, ec);
    return base;
}

std::filesystem::path baseline_file_path() {
    return app_data_root() / L"applied_baseline.json";
}

std::string wide_id_to_utf8(const std::wstring& w) {
    if (w.empty()) return {};
    int sz = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (sz <= 0) return {};
    std::string out(static_cast<size_t>(sz), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), sz, nullptr, nullptr);
    return out;
}
} // namespace

TweakResult OptimizerEngine::apply_one(size_t index) {
    if (index >= tweaks_.size()) return {false, false, L"Invalid tweak index"};
    if (!backup_created_) {
        create_snapshot();
    }
    auto res = tweaks_[index]->apply(snap_);
    std::wstring path;
    snap_.save_to_disk(path);
    std::wstring detail;
    TweakState inspected_st = tweaks_[index]->inspect(detail);
    TweakState st = (res.ok && res.reboot_needed && inspected_st == TweakState::Applied)
                        ? TweakState::RebootNeeded
                        : inspected_st;
    int pc = query_process_count();
    std::wstring log_msg = tweaks_[index]->name() + L": " + res.message;
    {
        std::lock_guard lock(mtx_);
        views_[index].state = st;
        views_[index].detail = detail;
        proc_count_ = pc;
        last_log_ = log_msg;
        if (res.ok && inspected_st == TweakState::Applied) {
            record_baseline_applied(wide_id_to_utf8(views_[index].id));
        }
        recompute_drift_locked();
    }
    log_.append(log_msg);
    return res;
}

TweakResult OptimizerEngine::revert_one(size_t index) {
    if (index >= tweaks_.size()) return {false, false, L"Invalid tweak index"};
    auto res = tweaks_[index]->revert(snap_);
    std::wstring detail;
    TweakState st = tweaks_[index]->inspect(detail);
    int pc = query_process_count();
    std::wstring log_msg = L"Reverted " + tweaks_[index]->name() + L": " + res.message;
    {
        std::lock_guard lock(mtx_);
        views_[index].state = st;
        views_[index].detail = detail;
        proc_count_ = pc;
        last_log_ = log_msg;
        if (res.ok) record_baseline_reverted(wide_id_to_utf8(views_[index].id));
        recompute_drift_locked();
    }
    log_.append(log_msg);
    return res;
}

bool OptimizerEngine::has_backup_snapshot() const {
    std::lock_guard lock(mtx_);
    return backup_created_ || snap_.has_snapshot();
}

TweakResult OptimizerEngine::apply_balanced_preset(BatchProgressFn on_progress) {
    SystemSummary before_sys = query_system_summary();
    int before_pc = query_process_count();
    auto before_ping = run_live_ping_probe(L"Cloudflare", L"1.1.1.1", 2);
    std::wstring rp_status;
    snap_.create_restore_point(L"FuckWindowsBai Balanced Gaming Preset", rp_status);

    bool on_bat = false;
    bool low_ram = false;
    bool has_ssd = true;
    {
        std::lock_guard lock(mtx_);
        on_bat = sys_info_.on_battery;
        low_ram = sys_info_.low_ram;
        has_ssd = sys_info_.has_ssd;
    }
    size_t ok = 0;
    size_t total_rec = 0;
    size_t skipped = 0;
    bool reboot = false;
    std::vector<size_t> applied_indices;
    std::vector<size_t> plan;
    for (size_t i = 0; i < tweaks_.size(); ++i) {
        if (tweaks_[i]->is_optional() ||
            logic::should_skip_tweak_for_hardware(tweaks_[i]->id(), on_bat, low_ram, has_ssd) ||
            logic::should_skip_tweak_for_balanced_preset(tweaks_[i]->id())) {
            ++skipped;
            continue;
        }
        plan.push_back(i);
    }
    total_rec = plan.size();
    for (size_t step = 0; step < plan.size(); ++step) {
        size_t i = plan[step];
        if (on_progress) on_progress(step + 1, total_rec, tweaks_[i]->name());
        auto r = tweaks_[i]->apply(snap_);
        if (r.ok) { ++ok; applied_indices.push_back(i); }
        if (r.reboot_needed) reboot = true;
    }
    std::wstring path;
    snap_.save_to_disk(path);
    inspect_all();
    {
        std::lock_guard lock(mtx_);
        for (size_t idx : applied_indices) {
            if (idx < views_.size() && views_[idx].state == TweakState::Applied) {
                record_baseline_applied(wide_id_to_utf8(views_[idx].id), false);
            }
        }
        save_baseline_ids();
        recompute_drift_locked();
    }

    auto after_ping = run_live_ping_probe(L"Cloudflare", L"1.1.1.1", 2);
    {
        std::lock_guard lock(mtx_);
        opt_comp_.valid = true;
        opt_comp_.preset_name = L"Balanced Gaming";
        opt_comp_.before_procs = before_pc;
        opt_comp_.after_procs = proc_count_;
        opt_comp_.before_ram_mb = before_sys.ram_used_mb;
        opt_comp_.after_ram_mb = sys_info_.ram_used_mb;
        opt_comp_.before_timer_100ns = before_sys.timer_cur_100ns;
        opt_comp_.after_timer_100ns = sys_info_.timer_cur_100ns;
        opt_comp_.before_ping_ms = (before_ping.stats.received > 0) ? before_ping.stats.avg_ms : -1;
        opt_comp_.after_ping_ms  = (after_ping.stats.received > 0) ? after_ping.stats.avg_ms : -1;
    }
    std::wstring msg = L"Balanced Gaming Preset: applied " + std::to_wstring(ok) + L"/" + std::to_wstring(total_rec) +
                       L" safest tweaks (Memory Compression & full download speeds preserved)" +
                       (reboot ? L" - Reboot recommended" : L"");
    set_log(msg);
    return {ok > 0, reboot, msg};
}

TweakResult OptimizerEngine::apply_safe_game_boost() {
    if (!backup_created_) {
        create_snapshot();
    }
    bool on_bat = false;
    bool low_ram = false;
    bool has_ssd = true;
    {
        std::lock_guard lock(mtx_);
        on_bat = sys_info_.on_battery;
        low_ram = sys_info_.low_ram;
        has_ssd = sys_info_.has_ssd;
    }
    size_t ok = 0;
    size_t total = 0;
    bool reboot = false;
    std::vector<size_t> applied_indices;
    for (size_t i = 0; i < tweaks_.size(); ++i) {
        if (!logic::is_safe_game_boost_tweak(tweaks_[i]->id())) continue;
        if (logic::should_skip_tweak_for_hardware(tweaks_[i]->id(), on_bat, low_ram, has_ssd)) continue;
        ++total;
        auto r = tweaks_[i]->apply(snap_);
        if (r.ok) { ++ok; applied_indices.push_back(i); }
        if (r.reboot_needed) reboot = true;
    }
    std::wstring path;
    snap_.save_to_disk(path);
    inspect_all();
    {
        std::lock_guard lock(mtx_);
        for (size_t idx : applied_indices) {
            if (idx < views_.size() && views_[idx].state == TweakState::Applied) {
                record_baseline_applied(wide_id_to_utf8(views_[idx].id), false);
            }
        }
        save_baseline_ids();
        recompute_drift_locked();
    }
    std::wstring msg = L"Game Boost: applied " + std::to_wstring(ok) + L"/" + std::to_wstring(total) +
                       L" safe responsiveness & scheduling tweaks" + (reboot ? L" (reboot recommended)" : L"");
    set_log(msg);
    return {ok > 0, reboot, msg};
}

TweakResult OptimizerEngine::apply_safe_lag_reduction() {
    if (!backup_created_) {
        create_snapshot();
    }
    size_t ok = 0;
    size_t total = 0;
    bool reboot = false;
    std::vector<size_t> applied_indices;
    for (size_t i = 0; i < tweaks_.size(); ++i) {
        if (!logic::is_safe_lag_reduction_tweak(tweaks_[i]->id())) continue;
        ++total;
        auto r = tweaks_[i]->apply(snap_);
        if (r.ok) { ++ok; applied_indices.push_back(i); }
        if (r.reboot_needed) reboot = true;
    }
    std::wstring path;
    snap_.save_to_disk(path);
    inspect_all();
    {
        std::lock_guard lock(mtx_);
        for (size_t idx : applied_indices) {
            if (idx < views_.size() && views_[idx].state == TweakState::Applied) {
                record_baseline_applied(wide_id_to_utf8(views_[idx].id), false);
            }
        }
        save_baseline_ids();
        recompute_drift_locked();
    }
    std::wstring msg = L"Lag Reduction: applied " + std::to_wstring(ok) + L"/" + std::to_wstring(total) +
                       L" safe TCP & DNS tweaks (full download speed preserved)" + (reboot ? L" (reboot recommended)" : L"");
    set_log(msg);
    return {ok > 0, reboot, msg};
}

TweakResult OptimizerEngine::apply_all(BatchProgressFn on_progress) {
    SystemSummary before_sys = query_system_summary();
    int before_pc = query_process_count();
    auto before_ping = run_live_ping_probe(L"Cloudflare", L"1.1.1.1", 2);
    std::wstring rp_status;
    snap_.create_restore_point(L"FuckWindowsBai Max Safe Preset", rp_status);

    bool on_bat = false;
    bool low_ram = false;
    bool has_ssd = true;
    {
        std::lock_guard lock(mtx_);
        on_bat = sys_info_.on_battery;
        low_ram = sys_info_.low_ram;
        has_ssd = sys_info_.has_ssd;
    }
    size_t ok = 0;
    size_t total_rec = 0;
    size_t skipped_opt = 0;
    size_t skipped_hw = 0;
    bool reboot = false;
    std::vector<size_t> applied_indices;
    std::vector<size_t> plan;
    for (size_t i = 0; i < tweaks_.size(); ++i) {
        if (tweaks_[i]->is_optional()) {
            ++skipped_opt;
            continue;
        }
        if (logic::should_skip_tweak_for_hardware(tweaks_[i]->id(), on_bat, low_ram, has_ssd)) {
            ++skipped_hw;
            continue;
        }
        plan.push_back(i);
    }
    total_rec = plan.size();
    for (size_t step = 0; step < plan.size(); ++step) {
        size_t i = plan[step];
        if (on_progress) on_progress(step + 1, total_rec, tweaks_[i]->name());
        auto r = tweaks_[i]->apply(snap_);
        if (r.ok) { ++ok; applied_indices.push_back(i); }
        if (r.reboot_needed) reboot = true;
    }
    std::wstring path;
    snap_.save_to_disk(path);
    inspect_all();
    {
        std::lock_guard lock(mtx_);
        for (size_t idx : applied_indices) {
            if (idx < views_.size() && views_[idx].state == TweakState::Applied) {
                record_baseline_applied(wide_id_to_utf8(views_[idx].id), false);
            }
        }
        save_baseline_ids();
        recompute_drift_locked();
    }

    auto after_ping = run_live_ping_probe(L"Cloudflare", L"1.1.1.1", 2);
    {
        std::lock_guard lock(mtx_);
        opt_comp_.valid = true;
        opt_comp_.preset_name = L"Competitive Preset";
        opt_comp_.before_procs = before_pc;
        opt_comp_.after_procs = proc_count_;
        opt_comp_.before_ram_mb = before_sys.ram_used_mb;
        opt_comp_.after_ram_mb = sys_info_.ram_used_mb;
        opt_comp_.before_timer_100ns = before_sys.timer_cur_100ns;
        opt_comp_.after_timer_100ns = sys_info_.timer_cur_100ns;
        opt_comp_.before_ping_ms = (before_ping.stats.received > 0) ? before_ping.stats.avg_ms : -1;
        opt_comp_.after_ping_ms  = (after_ping.stats.received > 0) ? after_ping.stats.avg_ms : -1;
    }
    std::wstring msg = L"Smart Preset: applied " + std::to_wstring(ok) + L"/" + std::to_wstring(total_rec) +
                       L" Safe tweaks (" + std::to_wstring(skipped_opt) + L" optional" +
                       (skipped_hw > 0 ? (L", " + std::to_wstring(skipped_hw) + L" hardware-guarded") : L"") +
                       L" skipped)" + (reboot ? L" - Reboot recommended" : L"");
    set_log(msg);
    return {ok > 0, reboot, msg};
}

TweakResult OptimizerEngine::revert_all() {
    size_t ok = 0;
    for (size_t i = 0; i < tweaks_.size(); ++i) {
        std::wstring cur_detail;
        TweakState cur_st = tweaks_[i]->inspect(cur_detail);
        if (cur_st == TweakState::Default) continue;
        if (tweaks_[i]->revert(snap_).ok) {
            ++ok;
            std::lock_guard lock(mtx_);
            record_baseline_reverted(wide_id_to_utf8(tweaks_[i]->id()), false);
        }
    }
    { std::lock_guard lock(mtx_); save_baseline_ids(); }
    inspect_all();
    std::wstring msg = (ok == 0)
        ? L"All tweak modules are already at stock Windows defaults"
        : (L"Reverted " + std::to_wstring(ok) + L" active tweak module(s) from snapshot");
    set_log(msg);
    return {true, ok > 0, msg};
}

TweakResult OptimizerEngine::apply_category(Category cat) {
    if (!backup_created_) {
        create_snapshot();
    }
    bool on_bat = false;
    bool low_ram = false;
    bool has_ssd = true;
    {
        std::lock_guard lock(mtx_);
        on_bat = sys_info_.on_battery;
        low_ram = sys_info_.low_ram;
        has_ssd = sys_info_.has_ssd;
    }
    size_t ok = 0;
    size_t total_rec = 0;
    size_t skipped_opt = 0;
    bool reboot = false;
    std::vector<size_t> applied_indices;
    for (size_t i = 0; i < tweaks_.size(); ++i) {
        if (tweaks_[i]->category() != cat) continue;
        if (tweaks_[i]->is_optional() ||
            logic::should_skip_tweak_for_hardware(tweaks_[i]->id(), on_bat, low_ram, has_ssd)) {
            ++skipped_opt;
            continue;
        }
        ++total_rec;
        auto r = tweaks_[i]->apply(snap_);
        if (r.ok) { ++ok; applied_indices.push_back(i); }
        if (r.reboot_needed) reboot = true;
    }
    std::wstring path;
    snap_.save_to_disk(path);
    inspect_all();
    {
        std::lock_guard lock(mtx_);
        for (size_t idx : applied_indices) {
            if (idx < views_.size() && views_[idx].state == TweakState::Applied) {
                record_baseline_applied(wide_id_to_utf8(views_[idx].id), false);
            }
        }
        save_baseline_ids();
        recompute_drift_locked();
    }

    std::wstring msg = std::wstring(category_label(cat)) + L": applied " + std::to_wstring(ok) +
                       L"/" + std::to_wstring(total_rec) + L" safe tweak(s)";
    if (skipped_opt > 0) msg += L" (" + std::to_wstring(skipped_opt) + L" optional skipped)";
    if (reboot) msg += L" - Reboot recommended";
    set_log(msg);
    return {ok > 0 || total_rec == 0, reboot, msg};
}

TweakResult OptimizerEngine::revert_category(Category cat) {
    size_t ok = 0;
    bool reboot = false;
    for (size_t i = 0; i < tweaks_.size(); ++i) {
        if (tweaks_[i]->category() != cat) continue;
        std::wstring cur_detail;
        if (tweaks_[i]->inspect(cur_detail) == TweakState::Default) continue;
        auto r = tweaks_[i]->revert(snap_);
        if (r.ok) {
            ++ok;
            std::lock_guard lock(mtx_);
            record_baseline_reverted(wide_id_to_utf8(tweaks_[i]->id()), false);
        }
        if (r.reboot_needed) reboot = true;
    }
    { std::lock_guard lock(mtx_); save_baseline_ids(); }
    inspect_all();
    std::wstring msg = (ok == 0)
        ? (std::wstring(category_label(cat)) + L": all tweaks already at stock defaults")
        : (std::wstring(category_label(cat)) + L": reverted " + std::to_wstring(ok) + L" active tweak(s)");
    set_log(msg);
    return {true, reboot, msg};
}

void OptimizerEngine::scan_startup() {
    StartupManager scanned;
    scanned.scan();
    size_t count = scanned.entries().size();
    int pc = query_process_count();
    std::wstring msg = L"Startup Manager refreshed (" + std::to_wstring(count) + L" startup items detected)";
    {
        std::lock_guard lock(mtx_);
        startup_ = std::move(scanned);
        proc_count_ = pc;
        last_log_ = msg;
    }
    log_.append(msg);
}

std::vector<StartupEntry> OptimizerEngine::snapshot_startup() const {
    std::lock_guard lock(mtx_);
    return startup_.entries();
}

TweakResult OptimizerEngine::toggle_startup(size_t index, bool enable) {
    std::wstring msg;
    bool ok = false;
    {
        std::lock_guard lock(mtx_);
        ok = startup_.set_enabled(index, enable, snap_, msg);
        if (ok) {
            std::wstring path;
            snap_.save_to_disk(path);
        }
        proc_count_ = query_process_count();
        last_log_ = msg;
    }
    log_.append(msg);
    return {ok, false, msg};
}

TweakResult OptimizerEngine::set_all_safe_startup(bool enable) {
    std::wstring msg;
    {
        std::lock_guard lock(mtx_);
        startup_.set_all(enable, snap_, msg);
        std::wstring path;
        snap_.save_to_disk(path);
        proc_count_ = query_process_count();
        last_log_ = msg;
    }
    log_.append(msg);
    return {true, false, msg};
}

SystemSummary OptimizerEngine::system_summary() const {
    std::lock_guard lock(mtx_);
    return sys_info_;
}

void OptimizerEngine::scan_appx() {
    AppxBrowser scanned;
    scanned.scan();
    size_t count = scanned.items().size();
    {
        std::lock_guard lock(mtx_);
        appx_browser_ = std::move(scanned);
    }
    set_log(L"AppX Browser scanned (" + std::to_wstring(count) + L" installed packages)");
}

std::vector<AppxItem> OptimizerEngine::snapshot_appx() const {
    std::lock_guard lock(mtx_);
    return appx_browser_.items();
}

TweakResult OptimizerEngine::remove_appx_item(size_t index) {
    std::wstring msg;
    bool ok = false;
    {
        std::lock_guard lock(mtx_);
        ok = appx_browser_.remove_item(index, msg);
    }
    set_log(msg);
    return {ok, false, msg};
}

void OptimizerEngine::scan_tasks() {
    ScheduledTaskManager scanned;
    scanned.scan();
    size_t count = scanned.items().size();
    {
        std::lock_guard lock(mtx_);
        task_mgr_ = std::move(scanned);
    }
    set_log(L"Scheduled Tasks scanned (" + std::to_wstring(count) + L" tasks listed)");
}

std::vector<ScheduledTaskItem> OptimizerEngine::snapshot_tasks() const {
    std::lock_guard lock(mtx_);
    return task_mgr_.items();
}

TweakResult OptimizerEngine::toggle_task(size_t index, bool enable) {
    std::wstring msg;
    bool ok = false;
    {
        std::lock_guard lock(mtx_);
        ok = task_mgr_.set_enabled(index, enable, msg);
    }
    set_log(msg);
    return {ok, false, msg};
}

std::vector<TroubleshootItem> OptimizerEngine::snapshot_troubleshooter() const {
    std::lock_guard lock(mtx_);
    return troubleshooter_.items();
}

TweakResult OptimizerEngine::run_troubleshooter(size_t index) {
    TweakResult res = troubleshooter_.run_fix(index, snap_);
    if (res.ok && (index == 9 || index == 22 || index == 31)) {
        std::lock_guard lock(mtx_);
        if (index == 9 || index == 31) {
            for (const char* id : {"amd_gpu", "amd_driver_latency", "amd_deep_driver", "gpu_latency", "gpu_hags"}) {
                record_baseline_reverted(id, false);
            }
        }
        if (index == 22 || index == 31) {
            for (const char* id : {"mem_compression_off", "mem_compression", "kernel_io"}) {
                record_baseline_reverted(id, false);
            }
        }
        save_baseline_ids();
        recompute_drift_locked();
    }
    set_log(res.message);
    inspect_all();
    return res;
}

TweakResult OptimizerEngine::open_windows_restore_ui() {
    TweakResult res = Troubleshooter::launch_system_restore_ui();
    set_log(res.message);
    return res;
}

void OptimizerEngine::load_baseline_ids() {
    std::ifstream in(baseline_file_path(), std::ios::binary);
    if (!in) return;
    std::ostringstream ss;
    ss << in.rdbuf();
    auto raw_ids = logic::parse_profile_json(ss.str());
    std::vector<std::string> clean;
    clean.reserve(raw_ids.size());
    for (auto& id : raw_ids) {
        if (logic::is_drift_trackable_tweak(id) &&
            std::find(clean.begin(), clean.end(), id) == clean.end()) {
            clean.push_back(std::move(id));
        }
    }
    bool pruned = (clean.size() != raw_ids.size());
    std::lock_guard lock(mtx_);
    baseline_ids_ = std::move(clean);
    if (pruned) save_baseline_ids();
}

void OptimizerEngine::save_baseline_ids() const {
    std::ofstream out(baseline_file_path(), std::ios::binary | std::ios::trunc);
    if (!out) return;
    out << logic::serialize_profile_json(baseline_ids_);
}

void OptimizerEngine::record_baseline_applied(const std::string& id, bool persist) {
    if (!logic::is_drift_trackable_tweak(id)) return;
    if (std::find(baseline_ids_.begin(), baseline_ids_.end(), id) == baseline_ids_.end()) {
        baseline_ids_.push_back(id);
        if (persist) save_baseline_ids();
    }
}

void OptimizerEngine::record_baseline_reverted(const std::string& id, bool persist) {
    auto it = std::find(baseline_ids_.begin(), baseline_ids_.end(), id);
    if (it != baseline_ids_.end()) {
        baseline_ids_.erase(it);
        if (persist) save_baseline_ids();
    }
}

void OptimizerEngine::recompute_drift_locked() {
    std::vector<std::pair<std::string, bool>> live;
    live.reserve(views_.size());
    for (const auto& tv : views_) {
        bool applied = (tv.state == TweakState::Applied || tv.state == TweakState::RebootNeeded);
        live.emplace_back(wide_id_to_utf8(tv.id), applied);
    }
    drifted_ids_ = logic::compute_drifted_tweak_ids(baseline_ids_, live);
}

void OptimizerEngine::refresh_health() {
    int pc = query_process_count();
    SystemSummary scanned = query_system_summary();
    {
        std::lock_guard lock(mtx_);
        proc_count_ = pc;
        sys_info_ = std::move(scanned);
        ram_history_.push_back(static_cast<float>(sys_info_.ram_load_pct));
        if (ram_history_.size() > 32) ram_history_.erase(ram_history_.begin());
    }
    set_log(L"Live system health refreshed");
}

void OptimizerEngine::refresh_live_metrics_fast() {
    int pc = query_process_count();
    SystemSummary cur;
    {
        std::lock_guard lock(mtx_);
        cur = sys_info_;
    }
    refresh_live_system_metrics(cur);
    std::lock_guard lock(mtx_);
    proc_count_ = pc;
    sys_info_.ram_total_mb = cur.ram_total_mb;
    sys_info_.ram_avail_mb = cur.ram_avail_mb;
    sys_info_.ram_used_mb = cur.ram_used_mb;
    sys_info_.ram_load_pct = cur.ram_load_pct;
    ram_history_.push_back(static_cast<float>(cur.ram_load_pct));
    if (ram_history_.size() > 32) ram_history_.erase(ram_history_.begin());
    sys_info_.timer_cur_100ns = cur.timer_cur_100ns;
    sys_info_.timer_min_100ns = cur.timer_min_100ns;
    sys_info_.power_plan_name = std::move(cur.power_plan_name);
}

size_t OptimizerEngine::drifted_count() const {
    std::lock_guard lock(mtx_);
    return drifted_ids_.size();
}

std::vector<std::wstring> OptimizerEngine::drifted_names() const {
    std::lock_guard lock(mtx_);
    std::vector<std::wstring> out;
    for (const auto& did : drifted_ids_) {
        for (const auto& tv : views_) {
            if (wide_id_to_utf8(tv.id) == did) {
                out.push_back(tv.name);
                break;
            }
        }
    }
    return out;
}

TweakResult OptimizerEngine::reapply_drifted() {
    std::vector<std::string> targets;
    {
        std::lock_guard lock(mtx_);
        targets = drifted_ids_;
    }
    if (targets.empty()) {
        std::wstring msg = L"No drifted tweaks detected";
        set_log(msg);
        return {true, false, msg};
    }

    size_t ok = 0;
    bool reboot = false;
    for (size_t i = 0; i < tweaks_.size(); ++i) {
        std::string tid = wide_id_to_utf8(tweaks_[i]->id());
        if (std::find(targets.begin(), targets.end(), tid) == targets.end()) continue;
        auto r = tweaks_[i]->apply(snap_);
        if (r.ok) ++ok;
        if (r.reboot_needed) reboot = true;
    }
    { std::lock_guard lock(mtx_); save_baseline_ids(); }
    std::wstring path;
    snap_.save_to_disk(path);
    inspect_all();

    std::wstring msg = L"Re-applied " + std::to_wstring(ok) + L"/" + std::to_wstring(targets.size()) +
                       L" drifted tweak(s)" + (reboot ? L" (reboot recommended)" : L"");
    set_log(msg);
    return {ok > 0, reboot, msg};
}

TweakResult OptimizerEngine::run_shader_cache_clean() {
    auto sum = clean_gpu_shader_caches_and_dumps();
    auto prev = preview_gpu_shader_caches_and_dumps();
    {
        std::lock_guard lock(mtx_);
        last_shader_clean_ = sum.message;
        shader_cache_preview_ = prev.summary;
    }
    set_log(sum.message);
    return {true, false, sum.message};
}

std::wstring OptimizerEngine::last_shader_clean_summary() const {
    std::lock_guard lock(mtx_);
    return last_shader_clean_;
}

void OptimizerEngine::scan_shader_cache_preview() {
    auto prev = preview_gpu_shader_caches_and_dumps();
    std::lock_guard lock(mtx_);
    shader_cache_preview_ = prev.summary;
}

std::wstring OptimizerEngine::shader_cache_preview_summary() const {
    std::lock_guard lock(mtx_);
    return shader_cache_preview_;
}

void OptimizerEngine::scan_top_processes() {
    scan_shader_cache_preview();
    auto scanned = scan_top_background_processes(15);
    const size_t cnt = scanned.size();
    int pc = query_process_count();
    {
        std::lock_guard lock(mtx_);
        top_procs_ = std::move(scanned);
        proc_count_ = pc;
    }
    set_log(L"Scanned top " + std::to_wstring(cnt) + L" background processes by RAM");
}

std::vector<ProcessInspectItem> OptimizerEngine::snapshot_top_processes() const {
    std::lock_guard lock(mtx_);
    return top_procs_;
}

TweakResult OptimizerEngine::lower_process_priority(size_t index) {
    ProcessInspectItem target;
    {
        std::lock_guard lock(mtx_);
        if (index >= top_procs_.size()) return {false, false, L"Process index out of range"};
        target = top_procs_[index];
    }
    std::wstring msg;
    bool ok = lower_background_process_priority(target.pid, target.name, msg);
    if (ok) scan_top_processes();
    set_log(msg);
    return {ok, false, msg};
}

TweakResult OptimizerEngine::kill_background_process(size_t index) {
    ProcessInspectItem target;
    {
        std::lock_guard lock(mtx_);
        if (index >= top_procs_.size()) return {false, false, L"Process index out of range"};
        target = top_procs_[index];
    }
    std::wstring msg;
    bool ok = terminate_background_process(target.pid, target.name, msg);
    if (ok) {
        Sleep(150);
        scan_top_processes();
    }
    set_log(msg);
    return {ok, false, msg};
}

TweakResult OptimizerEngine::run_ping_monitor(const std::wstring& label, const std::wstring& host) {
    auto res = run_live_ping_probe(label, host, 4);
    {
        std::lock_guard lock(mtx_);
        last_ping_ = res;
        for (int rtt : res.samples_ms) {
            if (rtt >= 0) {
                ping_history_.push_back(static_cast<float>(rtt));
                if (ping_history_.size() > 24) ping_history_.erase(ping_history_.begin());
            }
        }
    }
    set_log(res.summary_line);
    return {res.stats.received > 0, false, res.summary_line};
}

PingMonitorResult OptimizerEngine::last_ping_result() const {
    std::lock_guard lock(mtx_);
    return last_ping_;
}

bool OptimizerEngine::auto_reapply_logon_enabled() const {
    std::lock_guard lock(mtx_);
    return auto_reapply_logon_;
}

TweakResult OptimizerEngine::set_auto_reapply_logon(bool enable) {
    wchar_t exe_buf[MAX_PATH]{};
    DWORD n = GetModuleFileNameW(nullptr, exe_buf, MAX_PATH);
    std::wstring exe_path = (n > 0 && n < MAX_PATH) ? std::wstring(exe_buf, n) : std::wstring();

    std::wstring msg;
    bool ok = ScheduledTaskManager::set_auto_reapply_task(enable, exe_path, msg);
    if (ok) {
        std::lock_guard lock(mtx_);
        auto_reapply_logon_ = enable;
    }
    set_log(msg);
    return {ok, false, msg};
}


bool OptimizerEngine::weekly_cleanup_enabled() const {
    std::lock_guard lock(mtx_);
    return weekly_cleanup_;
}

TweakResult OptimizerEngine::set_weekly_cleanup(bool enable) {
    wchar_t exe_buf[MAX_PATH]{};
    DWORD n = GetModuleFileNameW(nullptr, exe_buf, MAX_PATH);
    std::wstring exe_path = (n > 0 && n < MAX_PATH) ? std::wstring(exe_buf, n) : std::wstring();

    std::wstring msg;
    bool ok = ScheduledTaskManager::set_weekly_cleanup_task(enable, exe_path, msg);
    if (ok) {
        std::lock_guard lock(mtx_);
        weekly_cleanup_ = enable;
    }
    set_log(msg);
    return {ok, false, msg};
}

TweakResult OptimizerEngine::apply_max_refresh_rate() {
    std::wstring msg;
    bool ok = apply_primary_monitor_max_refresh(msg);
    auto mon = detect_primary_monitor_refresh();
    {
        std::lock_guard lock(mtx_);
        sys_info_.monitor = std::move(mon);
    }
    set_log(msg);
    return {ok, false, msg};
}

OptimizationComparison OptimizerEngine::last_opt_comparison() const {
    std::lock_guard lock(mtx_);
    return opt_comp_;
}

void OptimizerEngine::clear_opt_comparison() {
    std::lock_guard lock(mtx_);
    opt_comp_ = {};
}

void OptimizerEngine::scan_installed_games() {
    GameScanner scanned;
    scanned.scan();
    const size_t cnt = scanned.entries().size();
    {
        std::lock_guard lock(mtx_);
        game_scanner_ = std::move(scanned);
    }
    set_log(L"Scanned Steam, Epic, Riot, GOG, Xbox & Custom games (" + std::to_wstring(cnt) + L" game(s) found)");
}

std::vector<GameEntry> OptimizerEngine::snapshot_games() const {
    std::lock_guard lock(mtx_);
    return game_scanner_.entries();
}

TweakResult OptimizerEngine::toggle_game_high_perf_gpu(size_t index, bool enable) {
    std::wstring msg;
    bool ok = false;
    {
        std::lock_guard lock(mtx_);
        ok = game_scanner_.set_high_perf_gpu(index, enable, msg);
    }
    set_log(msg);
    return {ok, false, msg};
}

TweakResult OptimizerEngine::toggle_game_high_cpu_prio(size_t index, bool enable) {
    std::wstring msg;
    bool ok = false;
    {
        std::lock_guard lock(mtx_);
        ok = game_scanner_.set_high_cpu_priority(index, enable, msg);
    }
    set_log(msg);
    return {ok, false, msg};
}

TweakResult OptimizerEngine::add_custom_game(const std::wstring& exe_path) {
    std::wstring msg;
    bool ok = false;
    {
        std::lock_guard lock(mtx_);
        ok = game_scanner_.add_custom_game(exe_path, msg);
    }
    set_log(msg);
    return {ok, false, msg};
}

TweakResult OptimizerEngine::toggle_game_disable_fso(size_t index, bool enable) {
    std::wstring msg;
    bool ok = false;
    {
        std::lock_guard lock(mtx_);
        ok = game_scanner_.set_disable_fso(index, enable, msg);
    }
    set_log(msg);
    return {ok, false, msg};
}

TweakResult OptimizerEngine::toggle_game_defender_excl(size_t index, bool enable) {
    std::wstring msg;
    bool ok = false;
    {
        std::lock_guard lock(mtx_);
        ok = game_scanner_.set_defender_exclusion(index, enable, msg);
    }
    set_log(msg);
    return {ok, false, msg};
}

TweakResult OptimizerEngine::boost_and_launch_game(size_t index) {
    std::wstring msg;
    bool ok = false;
    {
        std::lock_guard lock(mtx_);
        ok = game_scanner_.boost_and_launch(index, msg);
    }
    set_log(msg);
    return {ok, false, msg};
}

TweakResult OptimizerEngine::throttle_background_hogs() {
    auto sum = throttle_background_hogs_ecoqos();
    scan_top_processes();
    set_log(sum.message);
    return {true, false, sum.message};
}

TweakResult OptimizerEngine::restore_background_hogs() {
    auto sum = restore_throttled_processes_ecoqos();
    scan_top_processes();
    set_log(sum.message);
    return {true, false, sum.message};
}

size_t OptimizerEngine::throttled_hog_count() const {
    return currently_throttled_ecoqos_count();
}

TweakResult OptimizerEngine::export_profile_to_file(const std::wstring& file_path) {
    std::vector<std::string> ids;
    {
        std::lock_guard lock(mtx_);
        for (size_t i = 0; i < views_.size() && i < tweaks_.size(); ++i) {
            if (views_[i].state == TweakState::Applied || views_[i].state == TweakState::RebootNeeded) {
                std::wstring wid = tweaks_[i]->id();
                std::string aid;
                aid.reserve(wid.size());
                for (wchar_t ch : wid) aid.push_back(static_cast<char>(ch & 0x7F));
                ids.push_back(std::move(aid));
            }
        }
    }
    std::string json = logic::serialize_profile_json(ids);

    std::ofstream out(std::filesystem::path(file_path), std::ios::binary | std::ios::trunc);
    if (!out) {
        std::wstring msg = L"Failed to write profile file: " + file_path;
        set_log(msg);
        return {false, false, msg};
    }
    out.write(json.data(), static_cast<std::streamsize>(json.size()));
    out.close();

    std::wstring msg = L"Exported " + std::to_wstring(ids.size()) + L" active tweak(s) to profile JSON";
    set_log(msg);
    return {true, false, msg};
}

TweakResult OptimizerEngine::import_profile_from_file(const std::wstring& file_path, BatchProgressFn on_progress) {
    std::ifstream in(std::filesystem::path(file_path), std::ios::binary);
    if (!in) {
        std::wstring msg = L"Could not open profile file: " + file_path;
        set_log(msg);
        return {false, false, msg};
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    auto ids = logic::parse_profile_json(ss.str());
    if (ids.empty()) {
        std::wstring msg = L"Profile file contained 0 valid tweak IDs";
        set_log(msg);
        return {false, false, msg};
    }

    if (!backup_created_) {
        create_snapshot();
    }

    std::vector<size_t> targets;
    for (const auto& aid : ids) {
        std::wstring wid(aid.begin(), aid.end());
        for (size_t i = 0; i < tweaks_.size(); ++i) {
            if (logic::iequals_wide(tweaks_[i]->id(), wid)) {
                targets.push_back(i);
                break;
            }
        }
    }

    size_t applied = 0;
    bool reboot = false;
    for (size_t step = 0; step < targets.size(); ++step) {
        size_t i = targets[step];
        if (on_progress) on_progress(step + 1, targets.size(), tweaks_[i]->name());
        std::wstring detail;
        TweakState st = tweaks_[i]->inspect(detail);
        if (st == TweakState::Applied || st == TweakState::RebootNeeded) continue;
        auto res = tweaks_[i]->apply(snap_);
        if (res.ok) {
            ++applied;
            if (res.reboot_needed) reboot = true;
            std::wstring wid = tweaks_[i]->id();
            std::string aid;
            for (wchar_t ch : wid) aid.push_back(static_cast<char>(ch & 0x7F));
            record_baseline_applied(aid, false);
        }
    }
    save_baseline_ids();
    std::wstring spath;
    snap_.save_to_disk(spath);
    inspect_all();

    std::wstring msg = L"Imported profile: applied " + std::to_wstring(applied) + L" of " +
                       std::to_wstring(targets.size()) + L" matched tweak(s)";
    set_log(msg);
    return {true, reboot, msg};
}


std::vector<float> OptimizerEngine::snapshot_ram_history() const {
    std::lock_guard lock(mtx_);
    return ram_history_;
}

std::vector<float> OptimizerEngine::snapshot_ping_history() const {
    std::lock_guard lock(mtx_);
    return ping_history_;
}

} // namespace maxopt
