#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class SvchostConsolidationTweak : public ITweak {
public:
    std::wstring id() const override { return L"svchost_split"; }
    std::wstring name() const override { return L"Svchost Process Consolidation (Custom-OS Process Reduction)"; }
    std::wstring description() const override {
        return L"Raises SvcHostSplitThresholdInKB above installed RAM to merge 30-50 isolated svchost.exe processes into shared service hosts.";
    }
    std::wstring what_it_does() const override {
        return L"Windows 10/11 splits every service into its own svchost.exe process on PCs with more than 3.5 GB RAM, inflating Task Manager by 40-60+ processes. This sets HKLM\\SYSTEM\\CurrentControlSet\\Control\\SvcHostSplitThresholdInKB to your installed RAM in KB (minimum 64 GB), restoring compact shared service hosting like custom gaming OS builds.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot. Raises SvcHostSplitThresholdInKB above your installed RAM (minimum 64 GB) so Windows groups compatible background services into shared svchost.exe hosts instead of spawning 40-60 separate processes. Biggest single drop in Task Manager process count.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores your snapshot split threshold (or stock 3.5 GB Windows threshold) so services split back into isolated svchost.exe processes after reboot.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Official Windows service host grouping threshold used by Microsoft itself on systems with <=3.5 GB RAM. Trade-off: if one grouped service crashes, its shared host restarts together. Reboot required; fully reversible.";
    }
    Category category() const override { return Category::MemoryStorage; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
