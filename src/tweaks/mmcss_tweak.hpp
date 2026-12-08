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
    std::wstring what_it_does() const override {
        return L"Tunes the Multimedia Class Scheduler Service (MMCSS). Disables Windows background packet throttling during media playback (NetworkThrottlingIndex = 0xFFFFFFFF), reserves 90% CPU headroom for foreground multimedia/game threads (SystemResponsiveness = 10), and sets Tasks\\Games GPU Priority = 8, Priority = 6, Scheduling Category = High.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Standard Windows Multimedia registry keys under HKLM\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia. Reboot required to take full effect; fully reversible.";
    }
    Category category() const override { return Category::CpuKernel; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
