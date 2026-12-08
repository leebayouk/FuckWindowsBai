#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class UsbPowerLatencyTweak : public ITweak {
public:
    std::wstring id() const override { return L"usb_power_latency"; }
    std::wstring name() const override { return L"Disable USB Device Power Saving & Selective Suspend"; }
    std::wstring description() const override {
        return L"Disables EnhancedPowerManagementEnabled, AllowIdleIrpInD3, and SelectiveSuspendEnabled on present USB peripherals.";
    }
    std::wstring what_it_does() const override {
        return L"Enumerates present USB hubs and HID devices via SetupAPI and disables driver-level USB power-saving keys (EnhancedPowerManagementEnabled=0, AllowIdleIrpInD3=0, SelectiveSuspendEnabled=0) so gaming mice, keyboards, and USB DACs never drop polling rate or micro-sleep.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot. Turns off driver-level selective suspend and idle D3 sleep on all present USB hubs and HID peripherals so 1000 Hz+ gaming mice, keyboards, and USB headsets never micro-sleep or drop polling rate. Slightly increases laptop battery draw.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores each USB device's original EnhancedPowerManagementEnabled, AllowIdleIrpInD3, and SelectiveSuspendEnabled values from your snapshot. Reboot to apply.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Only modifies existing USB Device Parameters keys on present USB devices. Slightly higher battery draw on laptops; reboot required and fully reversible.";
    }
    Category category() const override { return Category::GpuInput; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
