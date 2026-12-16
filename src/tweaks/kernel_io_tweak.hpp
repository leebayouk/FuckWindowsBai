#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class KernelIoTweak : public ITweak {
public:
    std::wstring id() const override { return L"kernel_io"; }
    std::wstring name() const override { return L"Kernel RAM Resident, Power Throttling Off & NTFS I/O"; }
    std::wstring description() const override {
        return L"Keeps kernel/drivers in RAM (DisablePagingExecutive=1), disables Windows Power Throttling, and stops NTFS LastAccess writes (Fast Startup is managed separately).";
    }
    std::wstring what_it_does() const override {
        return L"Sets DisablePagingExecutive=1 (keeps core kernel drivers in physical RAM instead of paging to disk), PowerThrottlingOff=1 (prevents Windows from throttling background/foreground clocks), and NtfsDisableLastAccessUpdate=1 (eliminates redundant disk timestamp writes on every file read). Fast Startup is handled independently by FastStartupDisableTweak.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot. Keeps core Windows drivers and kernel code resident in RAM instead of paging to disk, disables Windows Power Throttling so foreground/background clocks do not drop unexpectedly, and stops NTFS from writing LastAccess timestamps on every file read.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores DisablePagingExecutive, PowerThrottlingOff, and NtfsDisableLastAccessUpdate to your snapshot values. Reboot to apply.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Does not modify bcdedit integrity, HVCI, VBS, or kernel code signing. Turning off Fast Startup actually improves Vanguard stability across reboots. Reboot required; fully reversible.";
    }
    Category category() const override { return Category::CpuKernel; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
