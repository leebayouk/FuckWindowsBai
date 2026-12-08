#include "core/engine.hpp"
#include "core/win_raii.hpp"
#include "tweaks/power_tweak.hpp"
#include "tweaks/msi_tweak.hpp"
#include "tweaks/mmcss_tweak.hpp"
#include "tweaks/nic_tweak.hpp"
#include "tweaks/service_tweak.hpp"
#include "tweaks/task_tweak.hpp"
#include "tweaks/shell_tweak.hpp"
#include "tweaks/appx_tweak.hpp"
#include "tweaks/memory_tweak.hpp"
#include "tweaks/svchost_tweak.hpp"
#include "tweaks/visual_edge_tweak.hpp"
#include "tweaks/kernel_io_tweak.hpp"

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
    // Power & Kernel
    tweaks_.push_back(std::make_unique<PowerPlanTweak>());
    tweaks_.push_back(std::make_unique<MmcssTweak>());
    tweaks_.push_back(std::make_unique<KernelIoTweak>());

    // Interrupts & Network
    tweaks_.push_back(std::make_unique<MsiInterruptTweak>());
    tweaks_.push_back(std::make_unique<NicLatencyTweak>());

    // Memory & Process Consolidation
    tweaks_.push_back(std::make_unique<SvchostConsolidationTweak>());
    tweaks_.push_back(std::make_unique<StandbyPurgeTweak>());

    // Services & Tasks (Strictly Vanguard-Safe)
    tweaks_.push_back(std::make_unique<ServiceDebloatTweak>(
        L"svc_telemetry",
        L"Disable Telemetry & Diagnostic Services",
        L"Disables DiagTrack, dmwappushservice, MapsBroker, WerSvc, RetailDemo, and Fax. Vanguard (vgc/vgk), Defender, and Store are locked safe.",
        L"Stops and sets 6 non-essential Windows services to Disabled via Service Control Manager: DiagTrack (Connected User Experiences & Telemetry), dmwappushservice (WAP Push routing), MapsBroker (Downloaded Maps Manager), WerSvc (Windows Error Reporting), RetailDemo, and Fax.",
        L"100% Vanguard-Safe. Hardcoded blocklist protects vgc, vgk, EventLog, BFE, Defender, CryptSvc, Dhcp, Dnscache, NlaSvc, AppXSvc, and GamingServices. Original start types are saved in your snapshot.",
        std::vector<std::wstring>{L"DiagTrack", L"dmwappushservice", L"MapsBroker", L"WerSvc", L"RetailDemo", L"Fax"}
    ));
    tweaks_.push_back(std::make_unique<ServiceDebloatTweak>(
        L"svc_deep_safe",
        L"Deep Custom-OS Safe Service Strip (16 Non-Essential Services)",
        L"Disables Diagnostic Policy/System/Service Hosts (DPS/Wdi*), PCA, Geolocation, SmartCard, Phone, Wallet, RemoteRegistry, and WMP Network.",
        L"Stops and disables 16 background services commonly stripped in custom gaming OS builds: DPS, WdiServiceHost, WdiSystemHost, PcaSvc, TrkWks, lfsvc, PhoneSvc, SCardSvr, ScDeviceEnum, SCPolicySvc, WalletService, SEMgrSvc, WMPNetworkSvc, wisvc, RemoteRegistry, and TabletInputService.",
        L"100% Vanguard-Safe. Eliminates ~10-16 background service instances and random diagnostic CPU spikes without touching networking, audio, Store, Defender, or anti-cheat dependencies. Fully reversible.",
        std::vector<std::wstring>{
            L"DPS", L"WdiServiceHost", L"WdiSystemHost", L"PcaSvc", L"TrkWks", L"lfsvc",
            L"PhoneSvc", L"SCardSvr", L"ScDeviceEnum", L"SCPolicySvc", L"WalletService",
            L"SEMgrSvc", L"WMPNetworkSvc", L"wisvc", L"RemoteRegistry", L"TabletInputService"
        }
    ));
    tweaks_.push_back(std::make_unique<ServiceDebloatTweak>(
        L"svc_sysmain",
        L"Disable SysMain (NVMe SSD Setup)",
        L"Stops background disk preloading on fast NVMe drives to avoid random background I/O spikes.",
        L"Stops and disables SysMain (formerly Superfetch), which preloads frequently used apps into RAM in the background. Useful on old mechanical HDDs, unnecessary on fast NVMe/SATA SSDs.",
        L"100% Vanguard-Safe. Recommended for SSD/NVMe users; if you run Windows off a spinning HDD, leave this enabled. Fully reversible.",
        std::vector<std::wstring>{L"SysMain"}
    ));
    tweaks_.push_back(std::make_unique<ServiceDebloatTweak>(
        L"svc_wsearch",
        L"Disable Windows Search Indexer (WSearch)",
        L"Stops continuous background file indexing (SearchIndexer.exe) to save RAM, disk I/O, and background processes.",
        L"Stops and disables the Windows Search indexing service (WSearch), removing SearchIndexer.exe and its filter/protocol host processes from running in the background.",
        L"100% Vanguard-Safe. Side effect: File Explorer and Start menu searches fall back to basic unindexed lookup (slower for searching inside documents, fine for launching apps). Fully reversible.",
        std::vector<std::wstring>{L"WSearch"}
    ));
    tweaks_.push_back(std::make_unique<ServiceDebloatTweak>(
        L"svc_spooler",
        L"Disable Print Spooler (No-Printer Gaming PC)",
        L"Stops spoolsv.exe if you do not print from this PC.",
        L"Stops and disables the Windows Print Spooler service (Spooler / spoolsv.exe). Removes a persistent background process and attack surface on gaming rigs without printers.",
        L"100% Vanguard-Safe. Only apply if you do not use local/network printers or Print-to-PDF. Revert anytime if you need to print.",
        std::vector<std::wstring>{L"Spooler"}
    ));
    tweaks_.push_back(std::make_unique<TelemetryTasksTweak>());

    // Shell, Edge, OneDrive & Safe AppX
    tweaks_.push_back(std::make_unique<ShellDebloatTweak>());
    tweaks_.push_back(std::make_unique<EdgeOneDriveVisualTweak>());
    tweaks_.push_back(std::make_unique<SafeAppxDebloatTweak>());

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
    snap_.create_restore_point(L"FuckWindows Vanguard-Safe Pre-Optimization", rp_status);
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
    snap_.create_restore_point(L"FuckWindows Vanguard-Safe Max Preset", rp_status);

    size_t ok = 0;
    bool reboot = false;
    for (size_t i = 0; i < tweaks_.size(); ++i) {
        auto r = tweaks_[i]->apply(snap_);
        if (r.ok) ++ok;
        if (r.reboot_needed) reboot = true;
    }
    std::wstring path;
    snap_.save_to_disk(path);
    inspect_all();

    std::wstring msg = L"Applied " + std::to_wstring(ok) + L"/" + std::to_wstring(tweaks_.size()) +
                       L" Max Vanguard-Safe tweaks" + (reboot ? L" (reboot to see full process drop)" : L"");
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
