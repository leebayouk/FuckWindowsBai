#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class SafeAppxDebloatTweak : public ITweak {
public:
    std::wstring id() const override { return L"safe_appx"; }
    std::wstring name() const override { return L"Remove Inbox Consumer AppX Bloat (Store & Gaming Safe)"; }
    std::wstring description() const override {
        return L"Removes and deprovisions Clipchamp, Bing News/Weather, Solitaire, Feedback Hub, Tips, and People. Keeps Store, WebView2, VCLibs, and Gaming Services.";
    }
    std::wstring what_it_does() const override {
        return L"Removes 8 strictly allowlisted consumer apps (Clipchamp, Bing News, Bing Weather, Solitaire, Feedback Hub, Get Started/Tips, People, Cortana stub) for all users and deprovisions them so Windows Updates do not reinstall them.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Never touches Microsoft Store, WebView2, VCLibs, UI.Xaml, Xbox Identity, or Gaming Services. Any removed consumer app can be reinstalled anytime from Microsoft Store.";
    }
    Category category() const override { return Category::Shell; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
