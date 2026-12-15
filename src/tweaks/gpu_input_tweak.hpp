#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class GpuLatencyTweak : public ITweak {
public:
    std::wstring id() const override { return L"gpu_latency"; }
    std::wstring name() const override { return L"Disable DWM MPO & Fullscreen Presentation Latency"; }
    std::wstring description() const override {
        return L"Disables DWM Multiplane Overlay (MPO) stutter and tunes DXGI fullscreen presentation flags (HAGS is separated into its own toggle).";
    }
    std::wstring what_it_does() const override {
        return L"Sets OverlayTestMode=5 under Dwm (disables Multiplane Overlay, fixing DX11/VALORANT alt-tab freezes and borderless frame pacing stutters) and configures GameConfigStore FSE flags for low presentation latency.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot. Disables Windows DWM Multiplane Overlay (MPO) to fix alt-tab freezes and borderless DX11 stutter without forcing HAGS.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores OverlayTestMode (re-enables MPO) and GameConfigStore values from your snapshot. Reboot to return to stock DWM presentation.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Officially documented by NVIDIA/AMD for MPO troubleshooting. Reboot required; fully reversible.";
    }
    Category category() const override { return Category::GpuInput; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

class GpuHagsTweak : public ITweak {
public:
    std::wstring id() const override { return L"gpu_hags"; }
    std::wstring name() const override { return L"Hardware-Accelerated GPU Scheduling (HAGS)"; }
    std::wstring description() const override {
        return L"Enables HAGS (HwSchMode=2). Required for DLSS/FSR Frame Generation, but separated here so you can safely test frame pacing on your GPU.";
    }
    std::wstring what_it_does() const override {
        return L"Sets HKLM\\SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers\\HwSchMode = 2.";
    }
    std::wstring on_enable_info() const override {
        return L"Offloads GPU scheduling to the dedicated hardware processor after reboot. Helpful on modern RTX/RX GPUs; revert if a specific DX12 title stutters.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores HwSchMode to your snapshot value or 1 (Disabled) after reboot.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe, marked Optional so you can A/B test HAGS independently from MPO/FSE fixes. Reboot required.";
    }
    Category category() const override { return Category::GpuInput; }
    bool requires_reboot() const override { return true; }
    bool is_optional() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

class InputLatencyTweak : public ITweak {
public:
    std::wstring id() const override { return L"input_latency"; }
    std::wstring name() const override { return L"Keyboard & HID Input Buffer Latency Tuning"; }
    std::wstring description() const override {
        return L"Minimizes keyboard repeat delay and trims mouse/keyboard HID input queue size to 20 (leaves Enhance Pointer Precision untouched).";
    }
    std::wstring what_it_does() const override {
        return L"Sets KeyboardDelay=0 and KeyboardSpeed=31, and lowers mouclass/kbdclass DataQueueSize from 100 to 20 to minimize HID buffer queuing. Does not modify Windows Enhance Pointer Precision or mouse sensitivity.";
    }
    std::wstring on_enable_info() const override {
        return L"Keyboard repeat delay drops to minimum and mouse/keyboard HID buffer queue size (20 instead of 100) takes effect after reboot. Your Windows mouse pointer precision and sensitivity settings remain untouched.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores your snapshot keyboard repeat settings and resets mouclass/kbdclass DataQueueSize back to 100 (reboot applies HID queue size).";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Does not inject drivers or hook input. Uses standard Windows Control Panel and HID class parameters. Reboot/sign-out recommended; fully reversible.";
    }
    Category category() const override { return Category::GpuInput; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
