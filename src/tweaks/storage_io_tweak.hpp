#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class StorageIoLatencyTweak : public ITweak {
public:
    std::wstring id() const override { return L"storage_nvme_io"; }
    std::wstring name() const override { return L"NVMe/SATA Link Sleep Off, NTFS Pool & SSD Prefetch Off"; }
    std::wstring description() const override {
        return L"Disables AHCI/NVMe idle sleep states on the active power plan, expands NTFS paged cache (NtfsMemoryUsage=2), and stops SSD prefetch churn.";
    }
    std::wstring what_it_does() const override {
        return L"Sets active power plan Disk Subgroup AHCI Link Power Management=Active (0), Primary NVMe Idle Timeout=0, and Disk Turn-Off=0 to prevent texture-streaming micro-stutter; sets NtfsMemoryUsage=2, ClearPageFileAtShutdown=0, and EnablePrefetcher/EnableSuperfetch=0.";
    }
    std::wstring on_enable_info() const override {
        return L"Disk sleep settings apply immediately; NTFS/Prefetch keys take effect after reboot. Prevents AHCI/NVMe drives from entering idle link sleep (stops texture-streaming hitches), expands NTFS paged cache (NtfsMemoryUsage=2), and turns off legacy Prefetch/Superfetch disk churn on SSDs.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores AHCI/NVMe idle power timeouts on your active power plan and reverts NtfsMemoryUsage, ClearPageFileAtShutdown, and Prefetcher keys from your snapshot.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Recommended for NVMe/SATA SSD desktops (eliminates drive wake-up hitches). Fully reversible.";
    }
    Category category() const override { return Category::MemoryStorage; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
