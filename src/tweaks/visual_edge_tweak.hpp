#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class EdgeOneDriveVisualTweak : public ITweak {
public:
    std::wstring id() const override { return L"edge_onedrive_visual"; }
    std::wstring name() const override { return L"Kill Edge Background Boost, OneDrive Sync & UI Overhead"; }
    std::wstring description() const override {
        return L"Stops Edge from running 8-12 background processes, disables OneDrive background sync, turns off UI transparency/animations, and blocks consumer app auto-installs.";
    }
    std::wstring what_it_does() const override {
        return L"Applies official Edge Group Policies (StartupBoostEnabled=0, BackgroundModeEnabled=0), OneDrive policy (DisableFileSyncNGSC=1), CloudContent policy (DisableWindowsConsumerFeatures=1), and disables desktop transparency, taskbar animations, and Start search highlights.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Cuts ~10-15 idle browser/cloud processes without uninstalling Edge or WebView2 (so apps that depend on WebView2 keep working). Note: disables OneDrive auto-sync; revert if you rely on OneDrive.";
    }
    Category category() const override { return Category::AppsDebloat; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
