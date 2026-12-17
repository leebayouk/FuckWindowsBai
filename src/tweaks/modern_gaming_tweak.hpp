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
    std::wstring name() const override { return L"Modern TCP Congestion Control (CUBIC, Auto-Tuning Normal & Fast Open)"; }
    std::wstring description() const override {
        return L"Sets TCP Auto-Tuning to Normal, enables TCP Fast Open, and uses stable CUBIC congestion control for consistent VPNs and full download speeds.";
    }
    std::wstring what_it_does() const override {
        return L"Configures netsh int tcp global autotuninglevel=normal and fastopen=enabled, and sets Internet/InternetCustom congestion control to CUBIC to avoid Windows BBR2 VPN and localhost issues.";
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


class BackgroundAppsDisableTweak : public ITweak {
public:
    std::wstring id() const override { return L"bg_apps_off"; }
    std::wstring name() const override { return L"Disable UWP Background Apps Globally"; }
    std::wstring description() const override {
        return L"Stops Microsoft Store/UWP apps from waking up in the background and causing frame-time hitches while gaming.";
    }
    std::wstring what_it_does() const override {
        return L"Sets per-user GlobalUserDisabled=1 and BackgroundAppGlobalToggle=0 (without forcing machine-wide LetAppsRunInBackground=2 policy) so UWP apps do not idle in background while Snip & Sketch and Security notifications keep working.";
    }
    std::wstring on_enable_info() const override {
        return L"Frees background RAM and stops Store/UWP apps from waking up mid-match. Win32 desktop apps like Discord, Steam, IDM, and games are unaffected.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores default Windows background app permissions from your snapshot.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe and Balanced-Safe. Only restricts UWP/Store background wakeups; Settings, Store downloads while open, and desktop apps keep working.";
    }
    Category category() const override { return Category::AppsDebloat; }
    bool requires_reboot() const override { return false; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

class FastStartupDisableTweak : public ITweak {
public:
    std::wstring id() const override { return L"fast_startup_off"; }
    std::wstring name() const override { return L"Disable Windows Fast Startup (Clean Kernel Boot)"; }
    std::wstring description() const override {
        return L"Disables hybrid shutdown (HiberbootEnabled=0) so every shutdown starts with a fresh kernel and clean GPU/NIC driver state.";
    }
    std::wstring what_it_does() const override {
        return L"Sets HKLM\\SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Power\\HiberbootEnabled = 0.";
    }
    std::wstring on_enable_info() const override {
        return L"Prevents stale kernel sessions, driver uptime creep, and post-shutdown stutter in DX12 games. Normal Sleep mode is unaffected.";
    }
    std::wstring on_disable_info() const override {
        return L"Re-enables Windows Fast Startup (HiberbootEnabled=1) or restores your snapshot value.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe and Balanced-Safe. Modern NVMe/SSD PCs boot cleanly in seconds and avoid hybrid-boot driver glitches.";
    }
    Category category() const override { return Category::MemoryStorage; }
    bool requires_reboot() const override { return false; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

class VbsHvciDisableTweak : public ITweak {
public:
    std::wstring id() const override { return L"vbs_hvci_off"; }
    std::wstring name() const override { return L"Disable Core Isolation (HVCI) & VBS Overhead"; }
    std::wstring description() const override {
        return L"Disables Memory Integrity (HVCI) and Virtualization-Based Security for 5-10% higher CPU/1% low FPS in heavy DX12 games (Optional).";
    }
    std::wstring what_it_does() const override {
        return L"Sets DeviceGuard\\EnableVirtualizationBasedSecurity=0 and Scenarios\\HypervisorEnforcedCodeIntegrity\\Enabled=0.";
    }
    std::wstring on_enable_info() const override {
        return L"Removes hypervisor memory-integrity overhead for noticeably smoother 1% lows in CPU-heavy single-player and DX12 games. Requires reboot.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores VBS and Memory Integrity (HVCI) to your snapshot values or Windows defaults. Requires reboot.";
    }
    std::wstring safety_note() const override {
        return L"CAUTION (Optional): Reduces kernel-level security and may prevent Riot Vanguard or FACEIT Anti-Cheat from launching on Windows 11. Skipped by Safe/Balanced presets.";
    }
    Category category() const override { return Category::CpuKernel; }
    bool requires_reboot() const override { return true; }
    bool is_optional() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
