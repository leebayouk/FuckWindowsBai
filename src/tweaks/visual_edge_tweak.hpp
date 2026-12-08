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
    std::wstring on_enable_info() const override {
        return L"Takes effect on next app close or sign-out. Stops Microsoft Edge from keeping 8-12 hidden background processes alive, disables OneDrive automatic file sync, blocks silent Windows consumer app installs, and disables desktop transparency and taskbar animations. WebView2 keeps working for apps that need it.";
    }
    std::wstring on_disable_info() const override {
        return L"Deletes or restores Edge StartupBoost/BackgroundMode, OneDrive sync policy, CloudContent, and transparency/animation settings from your snapshot.";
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
