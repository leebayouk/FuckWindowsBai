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
    Category category() const override { return Category::Shell; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
