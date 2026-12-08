#include "core/engine.hpp"
#include "core/win_raii.hpp"
#include "core/pure_logic.hpp"
#include <shlobj.h>
#include <filesystem>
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
#include "tweaks/svchost_tweak.hpp"
#include "tweaks/memory_tweak.hpp"
#include "tweaks/storage_tweak.hpp"
#include "tweaks/cleanup_tweak.hpp"
#include "tweaks/kernel_io_tweak.hpp"
#include "tweaks/ifeo_timer_tweak.hpp"
#include "tweaks/bcd_tweak.hpp"
#include "tweaks/cpu_mitigation_tweak.hpp"
#include "tweaks/audio_tweak.hpp"
#include "tweaks/gpu_deep_tweak.hpp"
#include "tweaks/privacy_ads_tweak.hpp"
#include "tweaks/wer_etw_tweak.hpp"
#include "tweaks/mem_comp_tweak.hpp"
#include "tweaks/net_advanced_tweak.hpp"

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

OptimizerEngine::OptimizerEngine()
    : booster_([this](const std::wstring& m) { set_log(m); }) {
    // 1. CPU, Power & Kernel
    tweaks_.push_back(std::make_unique<PowerPlanTweak>());
    tweaks_.push_back(std::make_unique<MmcssTweak>());
    tweaks_.push_back(std::make_unique<KernelIoTweak>());
    tweaks_.push_back(std::make_unique<TimerLatencyTweak>());
    tweaks_.push_back(std::make_unique<BcdTimerTweak>());
    tweaks_.push_back(std::make_unique<GamePriorityIfeoTweak>());
    tweaks_.push_back(std::make_unique<CpuMitigationsTweak>());
    tweaks_.push_back(std::make_unique<CpuIdleDisableTweak>());

    // 2. GPU, Audio & Input
    tweaks_.push_back(std::make_unique<MsiInterruptTweak>());
    tweaks_.push_back(std::make_unique<InterruptAffinityTweak>());
    tweaks_.push_back(std::make_unique<GpuLatencyTweak>());
    tweaks_.push_back(std::make_unique<NvidiaGpuTweak>());
    tweaks_.push_back(std::make_unique<AmdGpuTweak>());
    tweaks_.push_back(std::make_unique<InputLatencyTweak>());
    tweaks_.push_back(std::make_unique<UsbPowerLatencyTweak>());
    tweaks_.push_back(std::make_unique<AudioLatencyTweak>());
    tweaks_.push_back(std::make_unique<GpuDeepRegistryTweak>());

    // 3. Network & Latency
    tweaks_.push_back(std::make_unique<NicLatencyTweak>());
    tweaks_.push_back(std::make_unique<TcpQosTweak>());
    tweaks_.push_back(std::make_unique<NetworkRscLsoTweak>());
    tweaks_.push_back(std::make_unique<NetworkRssTuningTweak>());
    tweaks_.push_back(std::make_unique<DnsBenchmarkTweak>());
    tweaks_.push_back(std::make_unique<NetworkStackResetTweak>());

    // 4. Memory & Storage
    tweaks_.push_back(std::make_unique<SvchostConsolidationTweak>());
    tweaks_.push_back(std::make_unique<StandbyPurgeTweak>());
    tweaks_.push_back(std::make_unique<StorageTrimHibernationTweak>());
    tweaks_.push_back(std::make_unique<TempCacheCleanupTweak>());
    tweaks_.push_back(std::make_unique<MemoryCompressionTweak>());

    // 5. MS Apps & Shell Debloat
    tweaks_.push_back(std::make_unique<SafeAppxDebloatTweak>(
        L"appx_consumer",
        L"Debloat Microsoft Consumer, News, Office & Teams Apps",
        L"Removes & deprovisions Clipchamp, Bing News/Weather/Search, Solitaire, Feedback Hub, Tips, People, OfficeHub, Todos, Teams, Maps, Skype & Family.",
        L"Removes 18 preinstalled consumer Microsoft Store apps for all users and deprovisions them so Windows Updates do not reinstall them. Strictly protects Microsoft Store, WebView2, VCLibs, UI.Xaml, and Gaming Services.",
        L"100% Vanguard-Safe. Zero impact on VALORANT, Steam, or Riot Client. Any removed consumer app can be reinstalled anytime from Microsoft Store.",
        std::vector<std::wstring>{
            L"Clipchamp.Clipchamp", L"Microsoft.BingNews", L"Microsoft.BingWeather", L"Microsoft.BingSearch",
            L"Microsoft.MicrosoftSolitaireCollection", L"Microsoft.WindowsFeedbackHub", L"Microsoft.Getstarted",
            L"Microsoft.People", L"Microsoft.549981C3F5F10", L"Microsoft.MicrosoftOfficeHub",
            L"Microsoft.Todos", L"Microsoft.PowerAutomateDesktop", L"Microsoft.QuickAssist",
            L"Microsoft.WindowsMaps", L"Microsoft.SkypeApp", L"Microsoft.MixedReality.Portal",
            L"MicrosoftCorporationII.MicrosoftFamily", L"MicrosoftTeams"
        }
    ));
    tweaks_.push_back(std::make_unique<ShellDebloatTweak>());
    tweaks_.push_back(std::make_unique<EdgeOneDriveVisualTweak>());
    tweaks_.push_back(std::make_unique<PrivacyAdsTweak>());
    tweaks_.push_back(std::make_unique<ExplorerSnappinessTweak>());
    tweaks_.push_back(std::make_unique<SafeAppxDebloatTweak>(
        L"appx_xbox_media",
        L"Debloat Xbox Game Bar Overlay, Phone Link & Media Apps",
        L"Removes Xbox GamingOverlay, SpeechToText, Phone Link (YourPhone), Groove/Zune Music & Video, and Sound Recorder. Keeps Store & Xbox sign-in intact.",
        L"Removes 6 background-heavy Microsoft overlay and media packages (XboxGamingOverlay, XboxSpeechToTextOverlay, YourPhone, ZuneMusic, ZuneVideo, WindowsSoundRecorder) not needed for VALORANT or Steam games.",
        L"100% Vanguard-Safe (Optional). Leaves Microsoft Store, Xbox Identity Provider, and Gaming Services untouched.",
        std::vector<std::wstring>{
            L"Microsoft.XboxGamingOverlay", L"Microsoft.XboxSpeechToTextOverlay",
            L"Microsoft.YourPhone", L"Microsoft.ZuneMusic",
            L"Microsoft.ZuneVideo", L"Microsoft.WindowsSoundRecorder"
        },
        true
    ));
    tweaks_.push_back(std::make_unique<StoreGamingRemoveTweak>());

    // 6. Services & Tasks (Strictly Vanguard-Safe)
    tweaks_.push_back(std::make_unique<ServiceDebloatTweak>(
        L"svc_telemetry",
        L"Disable Telemetry & Diagnostic Services",
        L"Disables DiagTrack, dmwappushservice, MapsBroker, WerSvc, RetailDemo, and Fax. Vanguard (vgc/vgk), Defender, and Store are locked safe.",
        L"Stops and disables 6 telemetry/diagnostic services via Service Control Manager: DiagTrack, dmwappushservice, MapsBroker, WerSvc, RetailDemo, and Fax.",
        L"100% Vanguard-Safe. Hardcoded blocklist protects vgc, vgk, EventLog, BFE, Defender, CryptSvc, Dhcp, Dnscache, NlaSvc, AppXSvc, and GamingServices.",
        std::vector<std::wstring>{L"DiagTrack", L"dmwappushservice", L"MapsBroker", L"WerSvc", L"RetailDemo", L"Fax"}
    ));
    tweaks_.push_back(std::make_unique<ServiceDebloatTweak>(
        L"svc_deep_safe",
        L"Deep Non-Gaming Windows Services Strip (16 Services)",
        L"Disables Diagnostic Policy/System/Service Hosts (DPS/Wdi*), PCA, Geolocation, SmartCard, Phone, Wallet, RemoteRegistry, and WMP Network.",
        L"Stops and disables 16 background services commonly stripped in custom gaming OS builds: DPS, WdiServiceHost, WdiSystemHost, PcaSvc, TrkWks, lfsvc, PhoneSvc, SCardSvr, ScDeviceEnum, SCPolicySvc, WalletService, SEMgrSvc, WMPNetworkSvc, wisvc, RemoteRegistry, and TabletInputService.",
        L"100% Vanguard-Safe. Eliminates 10-16 background service instances without touching networking, audio, Store, Defender, or anti-cheat dependencies.",
        std::vector<std::wstring>{
            L"DPS", L"WdiServiceHost", L"WdiSystemHost", L"PcaSvc", L"TrkWks", L"lfsvc",
            L"PhoneSvc", L"SCardSvr", L"ScDeviceEnum", L"SCPolicySvc", L"WalletService",
            L"SEMgrSvc", L"WMPNetworkSvc", L"wisvc", L"RemoteRegistry", L"TabletInputService"
        }
    ));
    tweaks_.push_back(std::make_unique<WerEtwAutoLoggerTweak>());
    tweaks_.push_back(std::make_unique<ServiceDebloatTweak>(
        L"svc_sysmain",
        L"Disable SysMain (NVMe / SATA SSD Setup)",
        L"Stops background disk preloading on SSDs to avoid random background I/O spikes during matches.",
        L"Stops and disables SysMain (Superfetch), which preloads apps into RAM in the background. Unnecessary on NVMe/SATA SSDs.",
        L"100% Vanguard-Safe. Recommended for SSD/NVMe systems; leave enabled if Windows boots from a mechanical HDD.",
        std::vector<std::wstring>{L"SysMain"}
    ));
    tweaks_.push_back(std::make_unique<ServiceDebloatTweak>(
        L"svc_wsearch",
        L"Disable Windows Search Indexer (WSearch)",
        L"Stops continuous background file indexing (SearchIndexer.exe) to save RAM, disk I/O, and background processes.",
        L"Stops and disables WSearch, removing SearchIndexer.exe and its filter/protocol host processes from running in the background.",
        L"100% Vanguard-Safe. File Explorer searches fall back to basic unindexed lookup (app launching still works).",
        std::vector<std::wstring>{L"WSearch"}
    ));
    tweaks_.push_back(std::make_unique<TelemetryTasksTweak>());
    tweaks_.push_back(std::make_unique<ServiceDebloatTweak>(
        L"svc_spooler",
        L"Disable Print Spooler (No-Printer Gaming PC)",
        L"Stops spoolsv.exe if you do not print from this PC. Skipped by Apply All; toggle manually if desired.",
        L"Stops and disables the Windows Print Spooler service (Spooler / spoolsv.exe).",
        L"100% Vanguard-Safe (Optional). Only apply if you do not use printers or Print-to-PDF.",
        std::vector<std::wstring>{L"Spooler"},
        true
    ));
    tweaks_.push_back(std::make_unique<ServiceDebloatTweak>(
        L"svc_bt_bio",
        L"Disable Bluetooth & Biometrics (Wired Desktop PC)",
        L"Stops bthserv and WbioSrvc if you use wired peripherals and no fingerprint/Face unlock. Skipped by Apply All.",
        L"Stops and disables Bluetooth Support Service (bthserv) and Windows Biometric Service (WbioSrvc).",
        L"100% Vanguard-Safe (Optional). Do NOT apply if you use Bluetooth audio/controllers or Windows Hello.",
        std::vector<std::wstring>{L"bthserv", L"WbioSrvc"},
        true
    ));

    // 7. Defender & Updates
    tweaks_.push_back(std::make_unique<DefenderLowCpuTweak>());
    tweaks_.push_back(std::make_unique<DefenderDisableRemoveTweak>());
    tweaks_.push_back(std::make_unique<WindowsUpdateDisablerTweak>());

    views_.resize(tweaks_.size());
    for (size_t i = 0; i < tweaks_.size(); ++i) {
        views_[i].index = i;
        views_[i].id = tweaks_[i]->id();
        views_[i].name = tweaks_[i]->name();
        views_[i].description = tweaks_[i]->description();
        views_[i].what_it_does = tweaks_[i]->what_it_does();
        views_[i].safety_note = tweaks_[i]->safety_note();
        views_[i].category = tweaks_[i]->category();
        views_[i].requires_reboot = tweaks_[i]->requires_reboot();
        views_[i].is_optional = tweaks_[i]->is_optional();
    }
    proc_count_ = query_process_count();
    sys_info_ = query_system_summary();
}

void OptimizerEngine::inspect_all() {
    std::vector<std::pair<TweakState, std::wstring>> results(tweaks_.size());
    for (size_t i = 0; i < tweaks_.size(); ++i) {
        std::wstring detail;
        TweakState st = tweaks_[i]->inspect(detail);
        results[i] = {st, std::move(detail)};
    }
    startup_.scan();
    int pc = query_process_count();
    std::lock_guard lock(mtx_);
    for (size_t i = 0; i < views_.size(); ++i) {
        views_[i].state = results[i].first;
        views_[i].detail = std::move(results[i].second);
    }
    proc_count_ = pc;
    sys_info_ = query_system_summary();
}

std::vector<TweakView> OptimizerEngine::snapshot_views() const {
    std::lock_guard lock(mtx_);
    return views_;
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
    std::wstring msg = rp_status + L" | JSON: " + path;
    set_log(msg);
    return {true, false, msg};
}

TweakResult OptimizerEngine::apply_one(size_t index) {
    if (index >= tweaks_.size()) return {false, false, L"Invalid tweak index"};
    auto res = tweaks_[index]->apply(snap_);
    std::wstring path;
    snap_.save_to_disk(path);
    std::wstring detail;
    TweakState st = tweaks_[index]->inspect(detail);
    if (res.ok && res.reboot_needed) st = TweakState::RebootNeeded;
    int pc = query_process_count();
    {
        std::lock_guard lock(mtx_);
        views_[index].state = st;
        views_[index].detail = detail;
        proc_count_ = pc;
        last_log_ = tweaks_[index]->name() + L": " + res.message;
    log_.append(last_log_);
    }
    return res;
}

TweakResult OptimizerEngine::revert_one(size_t index) {
    if (index >= tweaks_.size()) return {false, false, L"Invalid tweak index"};
    auto res = tweaks_[index]->revert(snap_);
    std::wstring detail;
    TweakState st = tweaks_[index]->inspect(detail);
    int pc = query_process_count();
    {
        std::lock_guard lock(mtx_);
        views_[index].state = st;
        views_[index].detail = detail;
        proc_count_ = pc;
        last_log_ = L"Reverted " + tweaks_[index]->name() + L": " + res.message;
    log_.append(last_log_);
    }
    return res;
}

TweakResult OptimizerEngine::apply_all() {
    std::wstring rp_status;
    snap_.create_restore_point(L"FuckWindowsBai Max Safe Preset", rp_status);

    size_t ok = 0;
    size_t total_rec = 0;
    size_t skipped_opt = 0;
    bool reboot = false;
    for (size_t i = 0; i < tweaks_.size(); ++i) {
        if (tweaks_[i]->is_optional()) {
            ++skipped_opt;
            continue;
        }
        ++total_rec;
        auto r = tweaks_[i]->apply(snap_);
        if (r.ok) ++ok;
        if (r.reboot_needed) reboot = true;
    }
    std::wstring path;
    snap_.save_to_disk(path);
    inspect_all();

    std::wstring msg = L"Applied " + std::to_wstring(ok) + L"/" + std::to_wstring(total_rec) +
                       L" recommended Safe tweaks (" + std::to_wstring(skipped_opt) +
                       L" optional skipped)" + (reboot ? L" - Reboot recommended" : L"");
    set_log(msg);
    return {ok > 0, reboot, msg};
}

TweakResult OptimizerEngine::revert_all() {
    size_t ok = 0;
    for (size_t i = 0; i < tweaks_.size(); ++i) {
        if (tweaks_[i]->revert(snap_).ok) ++ok;
    }
    inspect_all();
    std::wstring msg = L"Reverted " + std::to_wstring(ok) + L" tweak module(s) from snapshot";
    set_log(msg);
    return {true, true, msg};
}


void OptimizerEngine::scan_startup() {
    std::lock_guard lock(mtx_);
    startup_.scan();
    proc_count_ = query_process_count();
    last_log_ = L"Startup Manager refreshed (" + std::to_wstring(startup_.entries().size()) + L" startup items detected)";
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
    return {ok, false, msg};
}

TweakResult OptimizerEngine::set_all_safe_startup(bool enable) {
    std::wstring msg;
    size_t changed = 0;
    {
        std::lock_guard lock(mtx_);
        changed = startup_.set_all(enable, snap_, msg);
        std::wstring path;
        snap_.save_to_disk(path);
        proc_count_ = query_process_count();
        last_log_ = msg;
    }
    return {changed > 0 || true, false, msg};
}


namespace {
std::filesystem::path default_profile_path() {
    wchar_t* prog_data = nullptr;
    std::filesystem::path base;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_ProgramData, 0, nullptr, &prog_data)) && prog_data) {
        base = std::filesystem::path(prog_data) / L"FuckWindowsBai" / L"profiles";
        CoTaskMemFree(prog_data);
    } else {
        base = std::filesystem::current_path() / L"profiles";
    }
    std::error_code ec;
    std::filesystem::create_directories(base, ec);
    return base / L"custom_profile.json";
}

std::string to_utf8_id(const std::wstring& w) {
    if (w.empty()) return {};
    int sz = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (sz <= 0) return {};
    std::string out(static_cast<size_t>(sz), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), sz, nullptr, nullptr);
    return out;
}
} // namespace

SystemSummary OptimizerEngine::system_summary() const {
    std::lock_guard lock(mtx_);
    return sys_info_;
}

TweakResult OptimizerEngine::export_profile_to(const std::wstring& path_opt) {
    std::vector<std::string> applied_ids;
    {
        std::lock_guard lock(mtx_);
        for (const auto& tv : views_) {
            if (tv.state == TweakState::Applied || tv.state == TweakState::RebootNeeded) {
                applied_ids.push_back(to_utf8_id(tv.id));
            }
        }
    }

    auto path = path_opt.empty() ? default_profile_path() : std::filesystem::path(path_opt);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        std::wstring err = L"Failed to write profile file: " + path.wstring();
        set_log(err);
        return {false, false, err};
    }
    out << logic::serialize_profile_json(applied_ids);
    out.close();

    std::wstring msg = L"Exported " + std::to_wstring(applied_ids.size()) + L" applied tweak(s) -> " + path.wstring();
    set_log(msg);
    return {true, false, msg};
}

TweakResult OptimizerEngine::import_profile_from(const std::wstring& path_opt) {
    auto path = path_opt.empty() ? default_profile_path() : std::filesystem::path(path_opt);
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        std::wstring err = L"No saved profile found at " + path.wstring() + L" (click Export Profile first)";
        set_log(err);
        return {false, false, err};
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    auto ids = logic::parse_profile_json(ss.str());
    if (ids.empty()) {
        std::wstring err = L"Profile file contains 0 tweak IDs";
        set_log(err);
        return {false, false, err};
    }

    std::wstring rp_status;
    snap_.create_restore_point(L"FuckWindowsBai Profile Import", rp_status);

    size_t applied = 0;
    bool reboot = false;
    for (size_t i = 0; i < tweaks_.size(); ++i) {
        std::string tid = to_utf8_id(tweaks_[i]->id());
        bool wanted = false;
        for (const auto& id : ids) {
            if (id == tid) { wanted = true; break; }
        }
        if (!wanted) continue;
        auto res = tweaks_[i]->apply(snap_);
        if (res.ok) ++applied;
        if (res.reboot_needed) reboot = true;
    }

    std::wstring snap_path;
    snap_.save_to_disk(snap_path);
    inspect_all();

    std::wstring msg = L"Imported profile: applied " + std::to_wstring(applied) + L"/" +
                       std::to_wstring(ids.size()) + L" tweak(s)" + (reboot ? L" (reboot recommended)" : L"");
    set_log(msg);
    return {applied > 0, reboot, msg};
}


void OptimizerEngine::scan_appx() {
    appx_browser_.scan();
    set_log(L"AppX Browser scanned (" + std::to_wstring(appx_browser_.items().size()) + L" installed packages)");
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
    task_mgr_.scan();
    set_log(L"Scheduled Tasks scanned (" + std::to_wstring(task_mgr_.items().size()) + L" tasks listed)");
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

void OptimizerEngine::set_game_booster(bool enabled) {
    booster_.set_booster_enabled(enabled);
    set_log(enabled ? L"Live Game Booster enabled (watching for VALORANT/CS2/GD/etc.)"
                    : L"Live Game Booster disabled");
}

void OptimizerEngine::set_auto_purge(bool enabled) {
    booster_.set_auto_purge_enabled(enabled);
    set_log(enabled ? L"Standby RAM Auto-Purge enabled (triggers below 2048 MB free)"
                    : L"Standby RAM Auto-Purge disabled");
}

TweakResult OptimizerEngine::quick_standby_purge() {
    long long freed = 0;
    bool ok = GameBooster::purge_standby_now(freed);
    std::wstring msg = ok ? (L"Standby RAM purged (+" + std::to_wstring(freed) + L" MB free)")
                          : L"Standby RAM purge failed";
    set_log(msg);
    return {ok, false, msg};
}

} // namespace maxopt
