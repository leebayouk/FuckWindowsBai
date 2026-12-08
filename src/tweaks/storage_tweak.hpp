#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class StorageTrimHibernationTweak : public ITweak {
public:
    std::wstring id() const override { return L"storage_trim_hiber"; }
    std::wstring name() const override { return L"SSD TRIM Verify, Disable 8.3 Filenames & Hibernation Off"; }
    std::wstring description() const override {
        return L"Ensures SSD TRIM is active, disables legacy 8.3 NTFS short-name overhead, and removes hiberfil.sys to reclaim gigabytes of SSD space.";
    }
    std::wstring what_it_does() const override {
        return L"Sets NtfsDisable8dot3NameCreation=1 and DisableDeleteNotify=0 (SSD TRIM ON) under FileSystem, and runs powercfg /h off to disable Hibernation and delete hiberfil.sys (freeing 6-16+ GB of C: drive space).";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Recommended on all desktop gaming SSDs. Note: disables Hibernate mode (Sleep mode still works). Fully reversible via Revert.";
    }
    Category category() const override { return Category::MemoryStorage; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
