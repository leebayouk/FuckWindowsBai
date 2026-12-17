#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class MsiInterruptTweak : public ITweak {
public:
    std::wstring id() const override { return L"msi_mode"; }
    std::wstring name() const override { return L"PCIe MSI Mode (GPU, NIC, USB xHCI)"; }
    std::wstring description() const override {
        return L"Enables Message Signaled Interrupts (MSISupported = 1) on PCIe display, network, and USB host controllers to reduce DPC latency.";
    }
    std::wstring what_it_does() const override {
        return L"Enumerates present PCIe Display, Network, and USB xHCI controllers via SetupAPI and sets MSISupported = 1 on devices whose driver already exposes an Interrupt Management key. Switches devices from legacy shared line-based IRQs to direct memory-write interrupts, reducing DPC/ISR latency spikes.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot. Switches your PCIe GPU, network adapter, and USB xHCI controllers from legacy shared line-based IRQs to direct Message Signaled Interrupts (MSI), cutting DPC/ISR latency spikes and audio/mouse hitches under heavy load.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores each PCIe device's original MSISupported registry value from your snapshot. Reboot to return devices to their prior interrupt mode.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Skips legacy USB EHCI/OHCI/UHCI controllers and Basic Display adapters to prevent boot hangs, and is excluded from 1-Click Balanced. Modern GPUs, NICs, and xHCI controllers natively support MSI. Reboot required; fully reversible.";
    }
    Category category() const override { return Category::GpuInput; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
