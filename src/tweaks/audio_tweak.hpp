#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class AudioLatencyTweak : public ITweak {
public:
    std::wstring id() const override { return L"audio_latency"; }
    std::wstring name() const override { return L"Audio Subsystem Latency (Ducking & Power-Save Off)"; }
    std::wstring description() const override {
        return L"Disables Windows communications audio ducking, disables audio endpoint power-saving idle timeouts, and reduces audio crackle/DPC spikes.";
    }
    std::wstring what_it_does() const override {
        return L"Sets HKCU\\Software\\Microsoft\\Multimedia\\Audio\\UserDuckingPreference = 3 (Do Nothing when voice chat activates) and disables ConservationIdleTime / PerformanceIdleTime / IdlePowerState on present HDAudio/USB audio driver PowerSettings keys.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Keeps Windows Audio service (AudioSrv) intact. Prevents USB DACs and Realtek codecs from sleeping between sounds. Fully reversible.";
    }
    Category category() const override { return Category::GpuInput; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
