#include "core/engine.hpp"
#include "core/win_raii.hpp"
#include "tweaks/power_tweak.hpp"
#include "tweaks/msi_tweak.hpp"
#include "tweaks/mmcss_tweak.hpp"
#include "tweaks/nic_tweak.hpp"
#include "tweaks/tcp_qos_tweak.hpp"
#include "tweaks/dns_rsc_tweak.hpp"
#include "tweaks/gpu_input_tweak.hpp"
#include "tweaks/usb_audio_tweak.hpp"
#include "tweaks/service_tweak.hpp"
#include "tweaks/task_tweak.hpp"
#include "tweaks/defender_tweak.hpp"
#include "tweaks/update_tweak.hpp"
#include "tweaks/shell_tweak.hpp"
#include "tweaks/visual_edge_tweak.hpp"
#include "tweaks/appx_tweak.hpp"
#include "tweaks/svchost_tweak.hpp"
#include "tweaks/memory_tweak.hpp"
#include "tweaks/storage_tweak.hpp"
#include "tweaks/cleanup_tweak.hpp"
#include "tweaks/kernel_io_tweak.hpp"
#include "tweaks/ifeo_timer_tweak.hpp"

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
    // 1. MS Apps Debloat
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
    tweaks_.push_back(std::make_unique<ShellDebloatTweak>());
    tweaks_.push_back(std::make_unique<EdgeOneDriveVisualTweak>());

    // 2. Services & Tasks (Strictly Vanguard-Safe)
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
    tweaks_.push_back(std::make_unique<TelemetryTasksTweak>());

    // 3. Defender & Updates
    tweaks_.push_back(std::make_unique<DefenderLowCpuTweak>());
    tweaks_.push_back(std::make_unique<DefenderDisableRemoveTweak>());
    tweaks_.push_back(std::make_unique<WindowsUpdateDisablerTweak>());

    // 4. CPU, Power & Kernel
    tweaks_.push_back(std::make_unique<PowerPlanTweak>());
    tweaks_.push_back(std::make_unique<MmcssTweak>());
    tweaks_.push_back(std::make_unique<KernelIoTweak>());
    tweaks_.push_back(std::make_unique<TimerLatencyTweak>());
    tweaks_.push_back(std::make_unique<GamePriorityIfeoTweak>());

    // 5. GPU & Input Latency
    tweaks_.push_back(std::make_unique<MsiInterruptTweak>());
    tweaks_.push_back(std::make_unique<GpuLatencyTweak>());
    tweaks_.push_back(std::make_unique<InputLatencyTweak>());
    tweaks_.push_back(std::make_unique<UsbPowerLatencyTweak>());

    // 6. Network
    tweaks_.push_back(std::make_unique<NicLatencyTweak>());
    tweaks_.push_back(std::make_unique<TcpQosTweak>());
    tweaks_.push_back(std::make_unique<NetworkRscLsoTweak>());

    // 7. Memory & Storage
    tweaks_.push_back(std::make_unique<SvchostConsolidationTweak>());
    tweaks_.push_back(std::make_unique<StandbyPurgeTweak>());
    tweaks_.push_back(std::make_unique<StorageTrimHibernationTweak>());
    tweaks_.push_back(std::make_unique<TempCacheCleanupTweak>());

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
}

void OptimizerEngine::inspect_all() {
    std::vector<std::pair<TweakState, std::wstring>> results(tweaks_.size());
    for (size_t i = 0; i < tweaks_.size(); ++i) {
        std::wstring detail;
        TweakState st = tweaks_[i]->inspect(detail);
        results[i] = {st, std::move(detail)};
    }
    int pc = query_process_count();
    std::lock_guard lock(mtx_);
    for (size_t i = 0; i < views_.size(); ++i) {
        views_[i].state = results[i].first;
        views_[i].detail = std::move(results[i].second);
    }
    proc_count_ = pc;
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
    std::lock_guard lock(mtx_);
    last_log_ = msg;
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

} // namespace maxopt
