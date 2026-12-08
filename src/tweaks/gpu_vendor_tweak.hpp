#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class NvidiaGpuTweak : public ITweak {
public:
    std::wstring id() const override { return L"nvidia_gpu_tune"; }
    std::wstring name() const override { return L"NVIDIA GeForce Latency & Telemetry (GTX 1050 Ti / 1650 / RTX)"; }
    std::wstring description() const override {
        return L"Disables Dynamic P-State downclocking stutter, spreads GPU DPCs across CPU cores, and strips NVIDIA telemetry tasks/services.";
    }
    std::wstring what_it_does() const override {
        return L"Targets present NVIDIA GPUs (VEN_10DE), sets DisableDynamicPstate=1 (prevents GTX 1050 Ti / GTX 1650 clock drops in light-load games like VALORANT and Geometry Dash) and RmGpsPsEnablePerCpuCoreDpc=1 (spreads GPU DPC interrupts across cores). Disables NvTelemetryContainer and NvTmRep/NvTmMon tasks while keeping NVIDIA Control Panel working.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot (shown only when an NVIDIA GPU is detected). Prevents GTX 1050 Ti / GTX 1650 / RTX cards from downclocking into low power states during light-load games like VALORANT or Geometry Dash, spreads GPU DPCs across CPU cores, and stops NVIDIA telemetry services/tasks. NVIDIA Control Panel keeps working normally; idle GPU power increases slightly.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores DisableDynamicPstate, RmGpsPsEnablePerCpuCoreDpc, DisplayPowerSaving, NvTelemetryContainer service, and NVIDIA scheduled tasks. Reboot to resume default dynamic GPU clocks.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Never modifies voltages, fan curves, or TDR crash recovery. Slightly higher idle wattage because dynamic P-state downclocking is off; reboot required and fully reversible.";
    }
    Category category() const override { return Category::GpuInput; }
    GpuVendor gpu_vendor() const override { return GpuVendor::Nvidia; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

class NvidiaDriverLatencyTweak : public ITweak {
public:
    std::wstring id() const override { return L"nvidia_driver_latency"; }
    std::wstring name() const override { return L"NVIDIA PowerMizer Max Perf, VRAM Refresh & Mid-Preemption Off"; }
    std::wstring description() const override {
        return L"Forces PowerMizer Level 1 (Max Perf), disables DRAM auto-refresh power-off stutter, and turns off DX11/DX12 mid-buffer preemption stalls.";
    }
    std::wstring what_it_does() const override {
        return L"Sets PowerMizerEnable=1, PowerMizerLevel=1, PowerMizerLevelAC=1, PerfLevelSrc=0x2222, and RmClkPowerOffDramOnAutoRefresh=0 on your NVIDIA display adapter, and disables EnableMidGfxPreemption, EnableMidBufferPreemption, EnableAsyncMidBufferPreemption, EnableSCGMidBufferPreemption, and EnableCEPreemption under nvlddmkm.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot. Locks NVIDIA PowerMizer to Max Performance (Level 1), disables VRAM auto-refresh power-off stutters, and turns off DX11/DX12 mid-buffer preemption stalls inside nvlddmkm for tighter frame times.";
    }
    std::wstring on_disable_info() const override {
        return L"Deletes or restores PowerMizer, PerfLevelSrc, DRAM refresh, and all 5 nvlddmkm preemption keys from your snapshot. Reboot to restore stock driver behavior.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Proven Pascal/Turing/Ampere low-latency driver parameters. Keeps TDR stability and NVCP intact; reboot required and fully reversible.";
    }
    Category category() const override { return Category::GpuInput; }
    GpuVendor gpu_vendor() const override { return GpuVendor::Nvidia; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

class NvidiaDeepDriverTweak : public ITweak {
public:
    std::wstring id() const override { return L"nvidia_deep_reg"; }
    std::wstring name() const override { return L"NVIDIA Deep Driver Latency (Preemption, HDCP & Async P-States Off)"; }
    std::wstring description() const override {
        return L"Disables kernel GPU scheduler preemption, HDCP handshake overhead, Tiled Display, and Async P-States, and enables Aggressive VBlank. Skipped by Apply All.";
    }
    std::wstring what_it_does() const override {
        return L"Sets GraphicsDrivers\\Scheduler\\EnablePreemption=0 and writes RMHdcpKeyglobZero=1, EnableTiledDisplay=0, DisableAsyncPStates=1, and RmEnableAggressiveVblank=1 on the active NVIDIA display adapter.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot (Optional/Advanced). Disables kernel GPU scheduler preemption, HDCP display handshake overhead, Tiled Display, and Async P-States while enabling Aggressive VBlank. Note: turning off HDCP can block DRM-protected 4K Netflix or Blu-ray playback on some monitors.";
    }
    std::wstring on_disable_info() const override {
        return L"Deletes or restores EnablePreemption, RMHdcpKeyglobZero (re-enables HDCP), EnableTiledDisplay, DisableAsyncPStates, and RmEnableAggressiveVblank. Reboot to restore DRM/HDCP playback and stock scheduling.";
    }
    std::wstring safety_note() const override {
        return L"ADVANCED / OPTIONAL (Vanguard-Safe). Disabling HDCP can block DRM-protected 4K Netflix/Blu-ray playback on some monitors. Reboot required; fully reversible.";
    }
    Category category() const override { return Category::GpuInput; }
    GpuVendor gpu_vendor() const override { return GpuVendor::Nvidia; }
    bool requires_reboot() const override { return true; }
    bool is_optional() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

class AmdGpuTweak : public ITweak {
public:
    std::wstring id() const override { return L"amd_gpu_tune"; }
    std::wstring name() const override { return L"AMD Radeon Polaris / RX 580 Latency & ULPS Off"; }
    std::wstring description() const override {
        return L"Disables ULPS power-state stutter, sets Flip Queue Size=1, forces Shader Cache ON, disables StutterMode, and enables KMD Anti-Lag.";
    }
    std::wstring what_it_does() const override {
        return L"Targets present AMD GPUs (VEN_1002), sets EnableUlps=0 (eliminates RX 580 / Polaris downclock and wake-up stutter), StutterMode=0, KMD_DeLagEnabled=1, UMD\\FlipQueueSize=1 (lowest DX11 render-ahead latency), and UMD\\ShaderCache=Always On. Disables AMD Crash Defender telemetry while keeping FreeSync intact.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot (shown only when an AMD Radeon GPU is detected). Disables Ultra Low Power State (ULPS) wake-up stutter common on RX 580 / Polaris cards, sets DX11 Flip Queue Size to 1 for lowest render-ahead lag, forces Shader Cache ON, enables KMD Anti-Lag, and disables AMD Crash Defender telemetry. FreeSync stays intact.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores EnableUlps, StutterMode, KMD_DeLagEnabled, default FlipQueueSize, AMD-Optimized ShaderCache, and AMD Crash Defender service. Reboot to apply.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Never touches voltages, overclocking, or thermal limits. Reboot required; fully reversible.";
    }
    Category category() const override { return Category::GpuInput; }
    GpuVendor gpu_vendor() const override { return GpuVendor::Amd; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

class AmdDriverLatencyTweak : public ITweak {
public:
    std::wstring id() const override { return L"amd_driver_latency"; }
    std::wstring name() const override { return L"AMD Deep Sleep Off, PCIe ASPM Off, Large Pages & Tessellation"; }
    std::wstring description() const override {
        return L"Disables SCLK deep-sleep clock drops and GPU PCIe L0s/L1 sleep, enables 2MB VRAM Large Pages, and sets Performance Texture/Tessellation.";
    }
    std::wstring what_it_does() const override {
        return L"Sets PP_SclkDeepSleepDisable=1, EnableAspmL0s=0, EnableAspmL1=0, KMD_EnableInternalLargePage=1, and UMD overrides TFQ=2 (Performance texture filtering), SurfaceFormatReplacements=1, and Tessellation_OPTION=2 (AMD optimized cap, strong FPS lift on RX 580 Polaris).";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot. Disables SCLK deep-sleep clock drops and GPU PCIe L0s/L1 link sleep, enables 2 MB internal VRAM Large Pages, and sets Performance Texture Filtering and AMD-optimized Tessellation cap (notable FPS lift on RX 580 Polaris GPUs).";
    }
    std::wstring on_disable_info() const override {
        return L"Restores PP_SclkDeepSleepDisable, PCIe ASPM, KMD Large Page, and UMD texture/tessellation defaults from your snapshot. Reboot to apply.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Standard AMD KMD/UMD performance parameters with zero voltage or thermal-limit changes. Reboot required; fully reversible.";
    }
    Category category() const override { return Category::GpuInput; }
    GpuVendor gpu_vendor() const override { return GpuVendor::Amd; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

class AmdDeepDriverTweak : public ITweak {
public:
    std::wstring id() const override { return L"amd_deep_reg"; }
    std::wstring name() const override { return L"AMD Deep Driver Latency (Direct DMA, GFXOFF & Clock Gating Off)"; }
    std::wstring description() const override {
        return L"Enables Direct Memory Access trigger, disables GFXOFF / VCE / UVD clock gating, and strips AMD User Experience tasks. Skipped by Apply All.";
    }
    std::wstring what_it_does() const override {
        return L"Sets DalAllowDirectMemoryAccessTrig=1, PP_GfxOffControl=0, EnableVceSwClockGating=0, EnableUvdClockGating=0, DisableDMACopy=0, and DisableBlockWrite=0 on the active AMD display adapter, and disables ModifyLinkUpdate / StartCN scheduled tasks.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot (Optional/Advanced). Enables Direct Memory Access trigger, disables GFXOFF and VCE/UVD clock gating so clocks never hesitate during frame transitions, and disables AMD User Experience tasks. Idle GPU wattage rises slightly while hardware thermal limits stay untouched.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores DalAllowDirectMemoryAccessTrig, PP_GfxOffControl, clock gating keys, and AMD telemetry tasks. Reboot to restore normal GPU power-saving states.";
    }
    std::wstring safety_note() const override {
        return L"ADVANCED / OPTIONAL (Vanguard-Safe). Higher idle GPU power draw because GFXOFF and clock gating are disabled; keeps hardware thermal protection intact. Reboot required; fully reversible.";
    }
    Category category() const override { return Category::GpuInput; }
    GpuVendor gpu_vendor() const override { return GpuVendor::Amd; }
    bool requires_reboot() const override { return true; }
    bool is_optional() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
