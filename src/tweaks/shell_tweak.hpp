#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class ShellDebloatTweak : public ITweak {
public:
    std::wstring id() const override { return L"shell_debloat"; }
    std::wstring name() const override { return L"Strip Game DVR, Copilot, Widgets, P2P Updates & Background UWP"; }
    std::wstring description() const override {
        return L"Keeps Windows Game Mode ON while disabling Game DVR capture, Copilot, Widgets, Bing Start search, Delivery Optimization P2P, and background UWP apps.";
    }
    Category category() const override { return Category::Shell; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
