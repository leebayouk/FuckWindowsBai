#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class MemoryCompressionTweak : public ITweak {
public:
    std::wstring id() const override { return L"mem_compression_off"; }
    std::wstring name() const override { return L"Disable Memory Compression & Large System Cache (32 GB+ RAM)"; }
    std::wstring description() const override {
        return L"Stops Windows from burning CPU cycles compressing RAM pages mid-match on 24 GB+ / 32 GB PCs and prioritizes game working sets. Skipped by Apply All.";
    }
    std::wstring what_it_does() const override {
        return L"Verifies installed RAM >= 24 GB, runs Disable-MMAgent -MemoryCompression so the kernel never compresses/decompresses RAM pages during gameplay, and sets LargeSystemCache=0 under Memory Management.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot (Optional/Advanced, automatically blocked below 24 GB RAM). Stops the Windows kernel from spending CPU cycles compressing/decompressing RAM pages during gameplay and sets LargeSystemCache=0. Trade-off: uses slightly more raw RAM, ideal for 32 GB+ rigs.";
    }
    std::wstring on_disable_info() const override {
        return L"Re-enables Windows Memory Compression (Enable-MMAgent -MemoryCompression) and restores LargeSystemCache from your snapshot after reboot.";
    }
    std::wstring safety_note() const override {
        return L"ADVANCED / OPTIONAL (Vanguard-Safe). Recommended ONLY for 24 GB+ / 32 GB RAM systems; automatically refuses to apply on 8-16 GB systems to avoid out-of-memory crashes. Reboot required; fully reversible.";
    }
    Category category() const override { return Category::MemoryStorage; }
    bool requires_reboot() const override { return true; }
    bool is_optional() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
