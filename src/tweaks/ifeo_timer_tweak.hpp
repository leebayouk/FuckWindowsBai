#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class TimerLatencyTweak : public ITweak {
public:
    std::wstring id() const override { return L"global_timer_res"; }
    std::wstring name() const override { return L"Windows 11 Global Timer Resolution & Coalescing Off"; }
    std::wstring description() const override {
        return L"Sets GlobalTimerResolutionRequests=1 so Windows 11 respects 0.5ms/1ms game timers, and disables timer coalescing delays.";
    }
    std::wstring what_it_does() const override {
        return L"Writes GlobalTimerResolutionRequests=1 under HKLM\\SYSTEM\\CurrentControlSet\\Control\\Session Manager\\kernel, plus CoalescingTimerInterval=0 under Power. Fixes Windows 11 22H2+ timer resolution clamping without touching bcdedit integrity flags.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot. Forces Windows 11 22H2+ to honor 0.5 ms / 1 ms high-precision timer requests system-wide instead of clamping background or borderless windows back to 15.6 ms, and turns off timer coalescing delays. Improves frame pacing and mouse/audio timing consistency.";
    }
    std::wstring on_disable_info() const override {
        return L"Removes or restores GlobalTimerResolutionRequests and CoalescingTimerInterval (and cleans any legacy SerializeTimerExpiration) from your snapshot. Reboot to return to default Windows timer coalescing.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Pure Windows kernel timer policy (never touches bcdedit hypervisor/testsigning/integrity flags). Reboot required; fully reversible.";
    }
    Category category() const override { return Category::CpuKernel; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

class GamePriorityIfeoTweak : public ITweak {
public:
    std::wstring id() const override { return L"game_ifeo_priority"; }
    std::wstring name() const override { return L"High CPU Priority Preset for Competitive Games (IFEO)"; }
    std::wstring description() const override {
        return L"Sets Windows IFEO PerfOptions CpuPriorityClass=High & IoPriority=High for PUBG (TslGame.exe), VALORANT, CS2, Dota 2, Fortnite, Apex, Overwatch, CoD, R6 & Geometry Dash.";
    }
    std::wstring what_it_does() const override {
        return L"Writes standard Image File Execution Options PerfOptions\\CpuPriorityClass=3 (High) for TslGame.exe (PUBG), VALORANT-Win64-Shipping.exe, cs2.exe, dota2.exe, FortniteClient-Win64-Shipping.exe, r5apex.exe, Overwatch.exe, cod.exe, RainbowSix.exe, and GeometryDash.exe so Windows automatically launches them at High CPU priority.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect immediately on your next game launch (no reboot needed). Whenever VALORANT, CS2, Geometry Dash, Fortnite, Apex Legends, Overwatch, or Dota 2 starts, Windows automatically assigns High CPU priority at process creation so background apps cannot steal CPU time during gunfights.";
    }
    std::wstring on_disable_info() const override {
        return L"Removes the PerfOptions\\CpuPriorityClass overrides from Image File Execution Options so those games launch at Normal Windows priority again.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Uses Windows' built-in process creation priority table with zero memory injection, hooks, or background daemons. Fully reversible.";
    }
    Category category() const override { return Category::CpuKernel; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
