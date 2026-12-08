#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class StandbyPurgeTweak : public ITweak {
public:
    std::wstring id() const override { return L"standby_purge"; }
    std::wstring name() const override { return L"Purge Standby Memory List (NtSetSystemInformation)"; }
    std::wstring description() const override {
        return L"Flushes cached standby RAM pages without touching active game working sets. Safe to run before launching VALORANT.";
    }
    std::wstring what_it_does() const override {
        return L"Enables SeProfileSingleProcessPrivilege and calls ntdll!NtSetSystemInformation (SystemMemoryListInformation / MemoryPurgeStandbyList) to flush stale cached file pages from the Windows Standby List back to Free RAM.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect immediately (no reboot needed). Flushes stale cached file pages out of the Windows Standby RAM list into Free RAM without touching active apps or running games. Best clicked right before launching a match if RAM feels sluggish.";
    }
    std::wstring on_disable_info() const override {
        return L"No revert needed. Windows automatically rebuilds its standby file cache in the background as you open apps and games.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Does not touch running processes, game memory, or kernel drivers. Best run right before launching a game if RAM is heavily cached; Windows naturally repopulates cache over time.";
    }
    Category category() const override { return Category::MemoryStorage; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
