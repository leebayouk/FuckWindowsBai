#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class InterruptAffinityTweak : public ITweak {
public:
    std::wstring id() const override { return L"irq_cpu_affinity"; }
    std::wstring name() const override { return L"Per-Device Interrupt CPU Core Affinity (Off Core 0)"; }
    std::wstring description() const override {
        return L"Pins PCIe GPU and USB xHCI controller interrupts off Core 0 onto dedicated cores to stop DPC collisions with game main threads.";
    }
    std::wstring what_it_does() const override {
        return L"Enumerates present PCIe Display (GPU) and USB xHCI controllers (leaving Network adapters free for Multi-Core RSS) via SetupAPI and sets Interrupt Management\\Affinity Policy DevicePolicy=4 (IrqPolicySpecifiedProcessors) with non-overlapping AssignmentSetOverride masks starting at Core 1.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot (requires 4+ logical CPUs). Assigns each PCIe GPU and USB controller (without breaking Multi-Core NIC RSS) to its own non-overlapping core starting at Core 1, keeping hardware interrupts off Core 0 where Windows and many DX11 game main threads run.";
    }
    std::wstring on_disable_info() const override {
        return L"Deletes AssignmentSetOverride and restores DevicePolicy on all touched PCIe devices so Windows resumes automatic multi-core interrupt balancing after reboot.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Standard Windows Plug-and-Play Interrupt Affinity Policy used by Microsoft's IntPolicy tool. Automatically skips CPUs with fewer than 4 logical threads. Reboot required; fully reversible.";
    }
    Category category() const override { return Category::GpuInput; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
