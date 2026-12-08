#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class MemoryCompressionTweak : public ITweak {
public:
    std::wstring id() const override { return L"mem_compression_off"; }
    std::wstring name() const override { return L"Disable Memory Compression & Large System Cache (16 GB+ RAM)"; }
    std::wstring description() const override {
        return L"Stops Windows from burning CPU cycles compressing RAM pages mid-match on 16 GB+ PCs and prioritizes game working sets. Skipped by Apply All.";
    }
    std::wstring what_it_does() const override {
        return L"Verifies installed RAM >= 12 GB, runs Disable-MMAgent -MemoryCompression so the kernel never compresses/decompresses RAM pages during gameplay, and sets LargeSystemCache=0 under Memory Management.";
    }
    std::wstring safety_note() const override {
        return L"ADVANCED / OPTIONAL (Vanguard-Safe). Recommended ONLY for 16 GB+ RAM systems; automatically refuses to apply on 8 GB systems to avoid out-of-memory crashes. Reboot required; fully reversible.";
    }
    Category category() const override { return Category::MemoryStorage; }
    bool requires_reboot() const override { return true; }
    bool is_optional() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
