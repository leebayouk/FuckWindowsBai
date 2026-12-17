#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class PowerPlanTweak : public ITweak {
public:
    std::wstring id() const override { return L"power_plan"; }
    std::wstring name() const override { return L"FuckWindowsBai High-Performance Power Plan & Scheduler"; }
    std::wstring description() const override {
        return L"Creates a custom power scheme (0% core parking, PCIe ASPM off, USB suspend off) and sets Win32PrioritySeparation = 0x26.";
    }
    std::wstring what_it_does() const override {
        return L"Duplicates Windows High Performance into a dedicated power plan, disables CPU core parking (100% min cores) while keeping 10% minimum processor state for full single-core boost headroom, disables PCIe Link State Power Management (ASPM), disables USB selective suspend, and sets Win32PrioritySeparation to 0x26 (short, variable quanta favoring the active foreground game window).";
    }
    std::wstring on_enable_info() const override {
        return L"Activates the custom FuckWindowsBai power scheme immediately (no reboot needed). All CPU cores stay unparked at 100% readiness, PCIe slots and USB ports stop entering low-power sleep, and the foreground game window gets shorter, higher-priority CPU time slices. Expect steadier 1% low FPS and lower input jitter; idle wattage and laptop battery drain increase slightly.";
    }
    std::wstring on_disable_info() const override {
        return L"Switches Windows back to your original power scheme saved in your snapshot (or Balanced), deletes the custom FuckWindowsBai power plan, and restores your previous Win32PrioritySeparation value immediately.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Uses official PowrProf power APIs and standard Windows scheduler settings. Side effect: slightly higher idle wattage and temperatures on laptops; fully reversible via Revert.";
    }
    Category category() const override { return Category::CpuKernel; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
