#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class VisualPerfPresetTweak : public ITweak {
public:
    std::wstring id() const override { return L"visual_perf_preset"; }
    std::wstring name() const override { return L"Visual Effects Gaming Preset (Clean Fonts, Zero Animations)"; }
    std::wstring description() const override {
        return L"Disables window minimize/maximize animations, shadows, and fade effects while keeping ClearType smooth fonts and thumbnails ON.";
    }
    std::wstring what_it_does() const override {
        return L"Sets VisualFXSetting=3 (Custom), disables WindowMetrics\\MinAnimate, ListviewShadow, and DWM fade/slide animations (UserPreferencesMask), while explicitly preserving FontSmoothing=2 and image thumbnails so Windows stays clean and readable.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect immediately via SystemParametersInfoW. Turns off window minimize/maximize animations, drop shadows, menu fades, and tooltip animations to reduce DWM compositor work, while explicitly keeping ClearType smooth fonts and image thumbnails ON so text stays sharp.";
    }
    std::wstring on_disable_info() const override {
        return L"Re-enables standard Windows window, menu, tooltip, and selection animations and restores VisualFXSetting from your snapshot immediately.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Per-user HKCU visual preferences that reduce DWM desktop composition work without making text jagged. Fully reversible.";
    }
    Category category() const override { return Category::AppsDebloat; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
