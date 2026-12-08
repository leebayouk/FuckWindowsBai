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
        return L"Writes GlobalTimerResolutionRequests=1 and SerializeTimerExpiration=0 under HKLM\\SYSTEM\\CurrentControlSet\\Control\\Session Manager\\kernel, plus CoalescingTimerInterval=0 under Power. Fixes Windows 11 22H2+ timer resolution clamping without touching bcdedit integrity flags.";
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
        return L"Sets Windows IFEO PerfOptions CpuPriorityClass=High for VALORANT, CS2, Geometry Dash, Fortnite, Apex, and Overwatch.";
    }
    std::wstring what_it_does() const override {
        return L"Writes standard Image File Execution Options PerfOptions\\CpuPriorityClass=3 (High) for VALORANT-Win64-Shipping.exe, cs2.exe, GeometryDash.exe, FortniteClient-Win64-Shipping.exe, r5apex.exe, and Overwatch.exe so Windows automatically launches them at High CPU priority.";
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
