#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class WinResponsivenessTweak : public ITweak {
public:
    std::wstring id() const override { return L"win_responsiveness"; }
    std::wstring name() const override { return L"Disable StickyKeys/FilterKeys Traps & Fast Shutdown"; }
    std::wstring description() const override {
        return L"Disables Shift-5x StickyKeys/ToggleKeys/FilterKeys game-interrupting popups and sets safe 2.5s/5s app and service shutdown timeouts without force-killing unsaved apps.";
    }
    std::wstring what_it_does() const override {
        return L"Sets Accessibility StickyKeys (506), ToggleKeys (58), and Keyboard Response (122) so hotkey popups never alt-tab you out of VALORANT or Geometry Dash, and sets HungAppTimeout=2500, WaitToKillAppTimeout=5000, LowLevelHooksTimeout=1000, and WaitToKillServiceTimeout=5000 without enabling AutoEndTasks.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect immediately (reboot/sign-out for full desktop timeout effect). Disables Shift-5x StickyKeys, ToggleKeys, and FilterKeys hotkey traps so spamming Shift/Ctrl in games never minimizes you, and shortens shutdown waits safely to 5 seconds without falsely flagging games during shader loads or force-closing unsaved work.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores original Windows Accessibility hotkey flags and default 5-20 second app/service shutdown wait timeouts from your snapshot.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Standard Windows Accessibility and Desktop responsiveness settings. Fully reversible.";
    }
    Category category() const override { return Category::GpuInput; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
