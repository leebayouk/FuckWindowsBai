#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class NvidiaGpuTweak : public ITweak {
public:
    std::wstring id() const override { return L"nvidia_gpu_tune"; }
    std::wstring name() const override { return L"NVIDIA GeForce Latency & Telemetry (GTX 1050 Ti / 1650)"; }
    std::wstring description() const override {
        return L"Disables Dynamic P-State downclocking stutter, spreads GPU DPCs across CPU cores, and strips NVIDIA telemetry tasks/services.";
    }
    std::wstring what_it_does() const override {
        return L"Auto-detects NVIDIA GPUs (VEN_10DE) under Display Class {4d36e968-...}, sets DisableDynamicPstate=1 (prevents GTX 1050 Ti / GTX 1650 clock drops in light-load games like VALORANT and Geometry Dash) and RmGpsPsEnablePerCpuCoreDpc=1 (spreads GPU DPC interrupts across cores). Disables NvTelemetryContainer and NvTmRep/NvTmMon tasks while keeping NVIDIA Control Panel working.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Never modifies voltages, fan curves, or TDR crash recovery. Side effect: slightly higher idle GPU wattage/temps because dynamic P-state downclocking is off. Auto-skips if no NVIDIA GPU is installed; reboot required and fully reversible.";
    }
    Category category() const override { return Category::GpuInput; }
    bool requires_reboot() const override { return true; }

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
        return L"Auto-detects AMD GPUs (VEN_1002) under Display Class {4d36e968-...}, sets EnableUlps=0 (eliminates RX 580 / Polaris downclock and wake-up stutter), StutterMode=0, KMD_DeLagEnabled=1, UMD\\FlipQueueSize=1 (lowest DX11 render-ahead latency), and UMD\\ShaderCache=Always On. Keeps AMD External Events (FreeSync) and thermal protections intact.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Never touches voltages, overclocking, or thermal throttling limits. Auto-skips if no AMD GPU is installed; reboot required and fully reversible.";
    }
    Category category() const override { return Category::GpuInput; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
