#include "core/engine.hpp"
#include "tweaks/power_tweak.hpp"
#include "tweaks/msi_tweak.hpp"
#include "tweaks/mmcss_tweak.hpp"
#include "tweaks/nic_tweak.hpp"
#include "tweaks/service_tweak.hpp"
#include "tweaks/task_tweak.hpp"
#include "tweaks/shell_tweak.hpp"
#include "tweaks/appx_tweak.hpp"
#include "tweaks/memory_tweak.hpp"

namespace maxopt {

OptimizerEngine::OptimizerEngine() {
    tweaks_.push_back(std::make_unique<PowerPlanTweak>());
    tweaks_.push_back(std::make_unique<MmcssTweak>());
    tweaks_.push_back(std::make_unique<MsiInterruptTweak>());
    tweaks_.push_back(std::make_unique<NicLatencyTweak>());
    tweaks_.push_back(std::make_unique<ServiceDebloatTweak>(
        L"svc_telemetry",
        L"Disable Telemetry & Diagnostic Services",
        L"Disables DiagTrack, dmwappushservice, MapsBroker, WerSvc, RetailDemo, and Fax. Vanguard (vgc/vgk), Defender, and Store are locked safe.",
        std::vector<std::wstring>{L"DiagTrack", L"dmwappushservice", L"MapsBroker", L"WerSvc", L"RetailDemo", L"Fax"}
    ));
    tweaks_.push_back(std::make_unique<ServiceDebloatTweak>(
        L"svc_sysmain",
        L"Disable SysMain (NVMe SSD Setup)",
        L"Stops background disk preloading on fast NVMe drives to avoid random background I/O spikes.",
        std::vector<std::wstring>{L"SysMain"}
    ));
    tweaks_.push_back(std::make_unique<TelemetryTasksTweak>());
    tweaks_.push_back(std::make_unique<ShellDebloatTweak>());
    tweaks_.push_back(std::make_unique<SafeAppxDebloatTweak>());
    tweaks_.push_back(std::make_unique<StandbyPurgeTweak>());

    views_.resize(tweaks_.size());
    for (size_t i = 0; i < tweaks_.size(); ++i) {
        views_[i].index = i;
        views_[i].id = tweaks_[i]->id();
        views_[i].name = tweaks_[i]->name();
        views_[i].description = tweaks_[i]->description();
        views_[i].category = tweaks_[i]->category();
        views_[i].requires_reboot = tweaks_[i]->requires_reboot();
    }
}

void OptimizerEngine::inspect_all() {
    std::vector<std::pair<TweakState, std::wstring>> results(tweaks_.size());
    for (size_t i = 0; i < tweaks_.size(); ++i) {
        std::wstring detail;
        TweakState st = tweaks_[i]->inspect(detail);
        results[i] = {st, std::move(detail)};
    }
    std::lock_guard lock(mtx_);
    for (size_t i = 0; i < views_.size(); ++i) {
        views_[i].state = results[i].first;
        views_[i].detail = std::move(results[i].second);
    }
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
    {
        std::lock_guard lock(mtx_);
        views_[index].state = st;
        views_[index].detail = detail;
        last_log_ = tweaks_[index]->name() + L": " + res.message;
    }
    return res;
}

TweakResult OptimizerEngine::revert_one(size_t index) {
    if (index >= tweaks_.size()) return {false, false, L"Invalid tweak index"};
    auto res = tweaks_[index]->revert(snap_);
    std::wstring detail;
    TweakState st = tweaks_[index]->inspect(detail);
    {
        std::lock_guard lock(mtx_);
        views_[index].state = st;
        views_[index].detail = detail;
        last_log_ = L"Reverted " + tweaks_[index]->name() + L": " + res.message;
    }
    return res;
}

TweakResult OptimizerEngine::apply_all() {
    std::wstring rp_status;
    snap_.create_restore_point(L"FuckWindows Vanguard-Safe Preset", rp_status);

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
                       L" Safe Gaming tweaks" + (reboot ? L" (reboot recommended)" : L"");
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
