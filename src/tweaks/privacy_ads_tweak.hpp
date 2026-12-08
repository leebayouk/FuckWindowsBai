#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class PrivacyAdsTweak : public ITweak {
public:
    std::wstring id() const override { return L"privacy_ads_strip"; }
    std::wstring name() const override { return L"Strip Windows Ads, Spotlight, Tips & Telemetry ID"; }
    std::wstring description() const override {
        return L"Disables Advertising ID, Tailored Experiences, Start Menu app ads, Lockscreen Spotlight, and Settings suggested content.";
    }
    std::wstring what_it_does() const override {
        return L"Disables AdvertisingInfo\\Enabled, TailoredExperiencesWithDiagnosticDataEnabled, ContentDeliveryManager SubscribedContent/SilentInstalledApps/RotatingLockScreenOverlayEnabled, and InputPersonalization typing telemetry so Windows stops pulling ad payloads in the background.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect immediately. Turns off Windows Advertising ID, Tailored Experiences, silent sponsored app installs, Lockscreen Spotlight overlays, Start Menu suggestions, and typing/ink personalization telemetry so Windows stops pulling ad payloads.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores all 11 ContentDeliveryManager, AdvertisingInfo, Privacy, and InputPersonalization values from your snapshot.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Pure per-user HKCU privacy and content-delivery flags. Zero impact on games, drivers, or updates; fully reversible.";
    }
    Category category() const override { return Category::AppsDebloat; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
