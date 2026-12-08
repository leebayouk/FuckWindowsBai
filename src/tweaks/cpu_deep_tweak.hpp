#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class CpuPowerDeepTweak : public ITweak {
public:
    std::wstring id() const override { return L"cpu_power_deep"; }
    std::wstring name() const override { return L"CPU Aggressive Boost Ramp & Hybrid P-Core Scheduling"; }
    std::wstring description() const override {
        return L"Tunes hidden PowrProf boost thresholds (10% ramp, 15ms check interval) and prefers performant P-Cores for game threads.";
    }
    std::wstring what_it_does() const override {
        return L"Configures official hidden Windows processor power attributes on your active power plan: Aggressive Boost Mode (2), Increase Threshold=10%, Decrease Threshold=8%, Increase Time=1, Time Check Interval=15ms, Core Parking Overutilization=100%, and Prefer Performant (P-Core) scheduling for short/foreground threads.";
    }
    std::wstring on_enable_info() const override {
        return L"Applies immediately to your active power plan. The CPU boosts to max clocks at just 10% load and checks utilization every 15 ms instead of waiting, while hybrid Intel/AMD CPUs steer foreground game threads onto fast P-Cores instead of efficiency E-Cores. Reduces frame-time dips when scenes suddenly get busy.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores standard Windows processor boost thresholds (30% increase threshold, 30 ms check interval, 60% parking overutilization) and default thread scheduling policy immediately.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Uses official PowrProf AC power plan GUIDs without touching voltages or overclocking. Fully reversible.";
    }
    Category category() const override { return Category::CpuKernel; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
