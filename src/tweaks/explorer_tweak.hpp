#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class ExplorerSnappinessTweak : public ITweak {
public:
    std::wstring id() const override { return L"explorer_snappy"; }
    std::wstring name() const override { return L"Classic Context Menu & Explorer Snappiness"; }
    std::wstring description() const override {
        return L"Restores the instant Windows 10 right-click menu on Windows 11, sets MenuShowDelay=0, and disables Explorer sync/cloud ads.";
    }
    std::wstring what_it_does() const override {
        return L"Registers HKCU\\Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}\\InprocServer32 = \"\" (restores the fast full context menu on Windows 11), sets Control Panel\\Desktop\\MenuShowDelay=0, disables Explorer ShowSyncProviderNotifications, and disables Start track-progs overhead.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after restarting explorer.exe or signing out. Restores the full instant Windows 10 right-click context menu on Windows 11 (no extra 'Show more options' click), sets MenuShowDelay to 0 ms, and turns off File Explorer sync/cloud ad banners.";
    }
    std::wstring on_disable_info() const override {
        return L"Deletes the classic context menu CLSID override and restores MenuShowDelay (400 ms) and Explorer settings so the default Windows 11 menu returns.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Per-user HKCU shell preferences only. Sign out or restart explorer.exe to see the classic right-click menu; fully reversible.";
    }
    Category category() const override { return Category::AppsDebloat; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
