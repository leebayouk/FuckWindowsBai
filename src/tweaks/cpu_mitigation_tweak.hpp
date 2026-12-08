#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class CpuMitigationsTweak : public ITweak {
public:
    std::wstring id() const override { return L"cpu_mitigations_off"; }
    std::wstring name() const override { return L"Disable CPU Spectre/Meltdown Software Mitigations"; }
    std::wstring description() const override {
        return L"Sets FeatureSettingsOverride=3 & Mask=3 to reclaim 3-10% CPU frame-time overhead on older Intel/AMD CPUs. Skipped by Apply All.";
    }
    std::wstring what_it_does() const override {
        return L"Writes FeatureSettingsOverride=3 and FeatureSettingsOverrideMask=3 under HKLM\\SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management to disable OS-level branch-target software mitigations.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot. Disables OS-level Spectre/Meltdown branch-target software mitigations, reclaiming 3% to 10% syscall and interrupt overhead on older 6th-9th gen Intel and Zen 1/2 CPUs. Trade-off: lowers protection against side-channel browser/local exploits.";
    }
    std::wstring on_disable_info() const override {
        return L"Deletes or restores FeatureSettingsOverride and FeatureSettingsOverrideMask from your snapshot so full Windows CPU security mitigations re-enable after reboot.";
    }
    std::wstring safety_note() const override {
        return L"ADVANCED / OPTIONAL. Reduces side-channel exploit mitigations in exchange for lower syscall/interrupt overhead (most noticeable on 6th-9th gen Intel & Zen 1/2). Vanguard-Safe; reboot required and fully reversible.";
    }
    Category category() const override { return Category::CpuKernel; }
    bool requires_reboot() const override { return true; }
    bool is_optional() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

class CpuIdleDisableTweak : public ITweak {
public:
    std::wstring id() const override { return L"cpu_idle_disable"; }
    std::wstring name() const override { return L"Disable CPU C-States / Idle (Pure Benchmark Mode)"; }
    std::wstring description() const override {
        return L"Sets Processor Idle Disable=1 on the active power plan for absolute minimum wake latency (100% C0 residency). Skipped by Apply All.";
    }
    std::wstring what_it_does() const override {
        return L"Writes AC value index 1 to Power GUID 5d76a2ca-e8c0-402f-a133-2158492d58ad (IDLEDISABLE) on the active Windows power scheme, preventing cores from entering C-states.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect immediately on your active AC power plan. Prevents CPU cores from entering deep C-States (100% C0 residency) for absolute minimum wake latency during benchmarks. WARNING: CPU idle temperatures and power draw will rise noticeably; use only on well-cooled desktops, never on laptops.";
    }
    std::wstring on_disable_info() const override {
        return L"Sets IDLEDISABLE back to 0 on your active power plan immediately, allowing CPU cores to enter normal C-States and dropping idle temperatures right away.";
    }
    std::wstring safety_note() const override {
        return L"ADVANCED / OPTIONAL. Significantly increases idle CPU temperature and power draw (desktops with strong cooling only; do NOT use on laptops). Revert anytime to restore normal idle temps.";
    }
    Category category() const override { return Category::CpuKernel; }
    bool is_optional() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
