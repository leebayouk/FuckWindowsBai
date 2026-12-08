#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class BcdTimerTweak : public ITweak {
public:
    std::wstring id() const override { return L"bcd_dynamic_tick"; }
    std::wstring name() const override { return L"BCD Disable Dynamic Tick (Vanguard-Safe Kernel Timer)"; }
    std::wstring description() const override {
        return L"Sets bcdedit disabledynamictick=yes for consistent kernel timer cadence without touching HVCI, Secure Boot, or integrity flags.";
    }
    std::wstring what_it_does() const override {
        return L"Queries bcdedit /enum {current} and applies bcdedit /set disabledynamictick yes so Windows keeps a steady clock interrupt interval instead of dynamically suspending timer ticks.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot. Keeps the Windows kernel clock interrupt running at a steady cadence instead of dynamically pausing ticks during low load, which reduces micro-stutter on some motherboards. Slightly raises idle CPU power usage on laptops.";
    }
    std::wstring on_disable_info() const override {
        return L"Deletes the custom disabledynamictick entry from your BCD store so Windows returns to default dynamic tick behavior after a reboot.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Strictly never modifies hypervisorlaunchtype, testsigning, or nointegritychecks. Slightly higher idle wattage on laptops. Reboot required; fully reversible.";
    }
    Category category() const override { return Category::CpuKernel; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
