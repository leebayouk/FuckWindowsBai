#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class DirectXWindowedVrrTweak : public ITweak {
public:
    std::wstring id() const override { return L"dx_windowed_vrr"; }
    std::wstring name() const override { return L"DirectX Windowed Flip-Model & VRR Optimization"; }
    std::wstring description() const override {
        return L"Enables Optimizations for Windowed Games (SwapEffectUpgradeEnable=1) and VRR (FreeSync/G-Sync) without clobbering AutoHDR.";
    }
    std::wstring what_it_does() const override {
        return L"Patches HKCU\\Software\\Microsoft\\DirectX\\UserGpuPreferences\\DirectXUserGlobalSettings to enable SwapEffectUpgradeEnable=1 and VRROptimizeEnable=1 while preserving any existing AutoHDREnable flag.";
    }
    std::wstring on_enable_info() const override {
        return L"Upgrades DirectX 10 and DirectX 11 windowed/borderless games from legacy BitBlt presentation to modern low-latency Flip Model, cutting frame latency and improving FreeSync/G-Sync pacing. Restart running games to take effect.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores your original DirectXUserGlobalSettings string from the snapshot (or sets SwapEffectUpgradeEnable=0 and VRROptimizeEnable=0).";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe and Balanced-Safe. Uses Microsoft's official Windows 11 Graphics Settings registry string. Does not affect DX12/Vulkan VRAM usage and is harmlessly ignored on Windows 10.";
    }
    Category category() const override { return Category::GpuInput; }
    bool requires_reboot() const override { return false; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

class WindowsRecallAiDisableTweak : public ITweak {
public:
    std::wstring id() const override { return L"win_recall_ai_off"; }
    std::wstring name() const override { return L"Disable Windows Recall AI Snapshots & Background Analysis"; }
    std::wstring description() const override {
        return L"Blocks Windows 11 Recall screen snapshotting (AllowRecallEnablement=0) and background AI data analysis via official Group Policy keys.";
    }
    std::wstring what_it_does() const override {
        return L"Writes AllowRecallEnablement=0 and DisableAIDataAnalysis=1 under HKLM and HKCU Policies\\Microsoft\\Windows\\WindowsAI to prevent periodic screen capture and AI indexing.";
    }
    std::wstring on_enable_info() const override {
        return L"Prevents Windows 11 24H2/25H2+ Recall from capturing background screenshots or indexing screen frames while gaming. Takes full effect after reboot.";
    }
    std::wstring on_disable_info() const override {
        return L"Removes the WindowsAI policy overrides or restores their original snapshot values so Windows Recall can be managed normally in Settings.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe and Balanced-Safe. Uses official Microsoft WindowsAI Group Policy keys and leaves Windows Search, Snip & Sketch, and Settings intact.";
    }
    Category category() const override { return Category::AppsDebloat; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

class TcpModernCongestionTweak : public ITweak {
public:
    std::wstring id() const override { return L"net_tcp_bbr_cubic"; }
    std::wstring name() const override { return L"Modern TCP Congestion Control (BBR2 / CUBIC & Full Download Speed)"; }
    std::wstring description() const override {
        return L"Sets TCP Auto-Tuning to Normal, enables TCP Fast Open, and selects BBR2 (with CUBIC fallback) for low bufferbloat AND fast IDM downloads.";
    }
    std::wstring what_it_does() const override {
        return L"Configures netsh int tcp global autotuninglevel=normal and fastopen=enabled, then sets Internet/InternetCustom congestion control to BBR2 (falling back to CUBIC on Windows 10).";
    }
    std::wstring on_enable_info() const override {
        return L"Improves TCP ramp-up and reduces queue-induced latency spikes without sacrificing high-speed multi-connection downloads in IDM, Steam, or browsers. Takes effect immediately.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores Windows default CUBIC congestion provider, normal auto-tuning, and default Fast Open state.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe and Balanced-Safe. Unlike aggressive NIC offload/coalescing tweaks, this keeps full download bandwidth intact while reducing bufferbloat.";
    }
    Category category() const override { return Category::Network; }
    bool requires_reboot() const override { return false; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
