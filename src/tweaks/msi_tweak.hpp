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
    Category category() const override { return Category::Interrupts; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
