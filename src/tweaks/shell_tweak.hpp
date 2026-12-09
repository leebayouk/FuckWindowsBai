#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class ShellDebloatTweak : public ITweak {
public:
    std::wstring id() const override { return L"shell_debloat"; }
    std::wstring name() const override { return L"Strip Game DVR, Copilot, Widgets & P2P Updates"; }
    std::wstring description() const override {
        return L"Keeps Windows Game Mode and Snip & Sketch (Win+Shift+S) ON while disabling Game DVR capture, Copilot, Widgets, Bing Start search, and Delivery Optimization P2P.";
    }
    std::wstring what_it_does() const override {
        return L"Writes official Windows Group Policy and GameBar registry values: forces Game Mode ON (AutoGameModeEnabled = 1), turns off Game DVR background capture, disables Copilot, Recall AI, Widgets (News & Interests), Bing web suggestions in Start, Delivery Optimization P2P bandwidth sharing, and sets telemetry policy to minimum. Leaves BackgroundAccessApplications enabled so Snip & Sketch (Win+Shift+S) works normally.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect immediately (sign-out/reboot for full Shell policy refresh). Forces Windows Game Mode ON while turning off Game DVR background recording, Copilot, Windows Recall AI snapshots, Widgets, Start Menu Bing web search, and Delivery Optimization P2P upload sharing. Preserves Snip & Sketch (Win+Shift+S). Note: Xbox Game Bar background clips are disabled.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores all GameBar, Copilot, Recall, Widgets, Search, and Delivery Optimization registry policies from your snapshot.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Keeps Game Mode, Snip & Sketch (Win+Shift+S), Microsoft Store, and Xbox sign-in working. Note: disables Xbox Game Bar background recording.";
    }
    Category category() const override { return Category::AppsDebloat; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
