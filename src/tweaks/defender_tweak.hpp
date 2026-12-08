#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class DefenderLowCpuTweak : public ITweak {
public:
    std::wstring id() const override { return L"defender_low_cpu"; }
    std::wstring name() const override { return L"Windows Defender Low-CPU Gaming Mode & Exclusions"; }
    std::wstring description() const override {
        return L"Keeps Defender ON for security/anti-cheat, caps scan CPU to 15%, disables sample submission, and excludes Riot/Steam/Epic game folders.";
    }
    std::wstring what_it_does() const override {
        return L"Applies official Defender policies (ScanAvgCPULoadFactor=15, SubmitSamplesConsent=2, SpynetReporting=0) and adds game library exclusions (C:\\Riot Games, Steam steamapps\\common, Epic Games) via Add-MpPreference so Defender does not scan game files mid-match.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect immediately. Keeps Windows Defender real-time protection ON, caps background scan CPU usage to 15%, turns off cloud sample uploads, and adds exclusions for Riot Games, Steam, and Epic Games folders so Defender stops scanning game files during matches.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores Defender scan CPU cap to 50%, re-enables default telemetry/MAPS reporting, and removes custom policy overrides.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Keeps Windows Defender and Security Center intact while removing background scan stutter. Fully reversible.";
    }
    Category category() const override { return Category::DefenderUpdates; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

class DefenderDisableRemoveTweak : public ITweak {
public:
    std::wstring id() const override { return L"defender_disable_remove"; }
    std::wstring name() const override { return L"Disable & Strip Windows Defender (Tamper Protection Off Required)"; }
    std::wstring description() const override {
        return L"Disables Defender real-time/behavior monitoring policies, scheduled scan tasks, SecurityHealth tray startup, and Defender services. Skipped by Apply All.";
    }
    std::wstring what_it_does() const override {
        return L"Writes DisableAntiSpyware=1, DisableRealtimeMonitoring=1, DisableBehaviorMonitoring=1, DisableOnAccessProtection=1, DisableScanOnRealtimeEnable=1, and DisableIOAVProtection=1; disables the 4 Windows Defender scheduled tasks; removes SecurityHealth tray autorun; and attempts to disable WinDefend, WdNisSvc, Sense, and SecurityHealthService.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot (Optional/Advanced). IMPORTANT: You MUST manually turn off 'Tamper Protection' in Windows Security -> Virus & threat protection -> Manage settings BEFORE clicking Apply, otherwise the Windows kernel blocks Defender service changes. Disables real-time/behavior/IOAV monitoring policies, the 4 Defender scan tasks, SecurityHealth tray startup, and Defender services. Leaves your PC without real-time antivirus.";
    }
    std::wstring on_disable_info() const override {
        return L"Removes all Defender disable policies, restores SecurityHealth tray startup, re-enables the 4 Defender scheduled tasks, and restores WinDefend/WdNisSvc/Sense/SecurityHealthService start types. Reboot to reactivate Windows Defender.";
    }
    std::wstring safety_note() const override {
        return L"OPTIONAL / ADVANCED. You MUST turn off 'Tamper Protection' in Windows Security -> Virus & threat protection settings before applying, otherwise Windows blocks kernel-protected Defender keys. Leaves your PC without real-time AV; revert anytime to re-enable.";
    }
    Category category() const override { return Category::DefenderUpdates; }
    bool requires_reboot() const override { return true; }
    bool is_optional() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
