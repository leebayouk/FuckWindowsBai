#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class GpuLatencyTweak : public ITweak {
public:
    std::wstring id() const override { return L"gpu_latency"; }
    std::wstring name() const override { return L"GPU Scheduling (HAGS), Disable MPO & Fullscreen Opts"; }
    std::wstring description() const override {
        return L"Enables Hardware-Accelerated GPU Scheduling, disables DWM Multiplane Overlay (MPO) stutter, and tunes DXGI fullscreen flags.";
    }
    std::wstring what_it_does() const override {
        return L"Sets HwSchMode=2 (enables Hardware-Accelerated GPU Scheduling), OverlayTestMode=5 under Dwm (disables Multiplane Overlay, fixing DX11/VALORANT alt-tab freezes and borderless frame pacing stutters), and configures GameConfigStore FSE flags so games run with lowest display presentation latency.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot. Turns on Hardware-Accelerated GPU Scheduling (HAGS), disables Windows DWM Multiplane Overlay (MPO) which fixes black-screen alt-tab freezes and borderless DX11 frame-pacing stutter, and configures DXGI fullscreen presentation flags.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores HwSchMode, OverlayTestMode (re-enables MPO), and GameConfigStore values from your snapshot. Reboot to return to stock DWM presentation.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Standard Windows GraphicsDrivers and DWM registry parameters officially documented by NVIDIA/AMD for MPO troubleshooting. Reboot required; fully reversible.";
    }
    Category category() const override { return Category::GpuInput; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

class InputLatencyTweak : public ITweak {
public:
    std::wstring id() const override { return L"input_latency"; }
    std::wstring name() const override { return L"Mouse & Keyboard Raw Input Latency Tuning"; }
    std::wstring description() const override {
        return L"Disables Enhance Pointer Precision (mouse accel), minimizes keyboard repeat delay, and trims mouse/keyboard input queue size to 20.";
    }
    std::wstring what_it_does() const override {
        return L"Sets MouseSpeed=0, MouseThreshold1=0, MouseThreshold2=0 (1:1 raw cursor movement without Windows acceleration), sets KeyboardDelay=0 and KeyboardSpeed=31, and lowers mouclass/kbdclass DataQueueSize from 100 to 20 to minimize HID buffer queuing.";
    }
    std::wstring on_enable_info() const override {
        return L"Mouse acceleration turns off immediately (raw 1:1 cursor movement) and keyboard repeat delay drops to minimum; reduced mouse/keyboard HID buffer queue size (20 instead of 100) takes effect after reboot. Gives consistent muscle-memory aim and minimal HID queuing.";
    }
    std::wstring on_disable_info() const override {
        return L"Immediately restores your snapshot mouse acceleration parameters via SystemParametersInfoW and resets mouclass/kbdclass DataQueueSize back to 100 (reboot applies HID queue size).";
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
