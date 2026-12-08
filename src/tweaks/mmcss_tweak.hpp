#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class MmcssTweak : public ITweak {
public:
    std::wstring id() const override { return L"mmcss_games"; }
    std::wstring name() const override { return L"MMCSS Gaming Priority & Network Throttling Off"; }
    std::wstring description() const override {
        return L"Sets NetworkThrottlingIndex = 0xFFFFFFFF, SystemResponsiveness = 10, and raises Tasks\\Games GPU and CPU scheduling priority.";
    }
    Category category() const override { return Category::Power; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
