#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class GpuDeepRegistryTweak : public ITweak {
public:
    std::wstring id() const override { return L"gpu_deep_reg"; }
    std::wstring name() const override { return L"GPU Deep Driver Latency (NV Preemption/HDCP Off, AMD DMA)"; }
    std::wstring description() const override {
        return L"Applies advanced vendor-specific driver registry tweaks (NVIDIA EnablePreemption=0, HDCP Off; AMD DirectMemoryAccess=1). Skipped by Apply All.";
    }
    std::wstring what_it_does() const override {
        return L"Auto-detects installed GPU vendor: on NVIDIA writes EnablePreemption=0 under nvlddmkm\\GraphicsDrivers and RMHdcpKeyglobZero=1 + EnableTiledDisplay=0 on the display adapter; on AMD writes DalAllowDirectMemoryAccessTrig=1 and PP_ThermalAutoThrottlingEnable=0.";
    }
    std::wstring safety_note() const override {
        return L"ADVANCED / OPTIONAL. Disabling HDCP can block DRM-protected 4K Netflix/Blu-ray playback on some monitors. Auto-skips inapplicable vendor keys; reboot required and fully reversible.";
    }
    Category category() const override { return Category::GpuInput; }
    bool requires_reboot() const override { return true; }
    bool is_optional() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
