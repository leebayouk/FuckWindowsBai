#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class WindowsUpdateDisablerTweak : public ITweak {
public:
    std::wstring id() const override { return L"windows_update_disable"; }
    std::wstring name() const override { return L"Disable Windows Update (Policies, Services & Tasks)"; }
    std::wstring description() const override {
        return L"Stops automatic Windows Updates, driver overwrites, wuauserv/UsoSvc services, and UpdateOrchestrator scheduled scans. Skipped by Apply All.";
    }
    std::wstring what_it_does() const override {
        return L"Sets official Windows Update Group Policies (NoAutoUpdate=1, AUOptions=1, ExcludeWUDriversInQualityUpdate=1, DoNotConnectToWindowsUpdateInternetLocations=1), stops and disables wuauserv and UsoSvc, and disables UpdateOrchestrator background scan tasks so updates never download or reboot mid-match.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot (Optional/Advanced). Blocks automatic Windows Updates, stops forced GPU driver overwrites, disables wuauserv and UsoSvc (automatically bypassing Access Denied via elevated registry ownership when needed), and disables UpdateOrchestrator scan tasks so updates never download or reboot mid-match. Note: Microsoft Store app installs and Windows security patches will pause while applied.";
    }
    std::wstring on_disable_info() const override {
        return L"Removes Windows Update Group Policies, re-enables wuauserv and UsoSvc, and re-enables UpdateOrchestrator tasks so you can check for security updates or install Store apps again.";
    }
    std::wstring safety_note() const override {
        return L"OPTIONAL / Vanguard-Safe. Prevents background update downloads and forced GPU driver overwrites. Note: click Revert temporarily whenever you want to install Windows security patches or Microsoft Store apps that depend on wuauserv.";
    }
    Category category() const override { return Category::DefenderUpdates; }
    bool requires_reboot() const override { return true; }
    bool is_optional() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
