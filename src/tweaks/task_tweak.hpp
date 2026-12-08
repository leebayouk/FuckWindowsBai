#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class TelemetryTasksTweak : public ITweak {
public:
    std::wstring id() const override { return L"telemetry_tasks"; }
    std::wstring name() const override { return L"Disable Telemetry & CEIP Scheduled Tasks"; }
    std::wstring description() const override {
        return L"Disables Compatibility Appraiser, CEIP Consolidator, UsbCeip, Feedback DmClient, and WER QueueReporting via ITaskService.";
    }
    std::wstring what_it_does() const override {
        return L"Uses Windows Task Scheduler COM (ITaskService) to disable 6 background telemetry tasks (Microsoft Compatibility Appraiser, ProgramDataUpdater, Consolidator, UsbCeip, DmClient, QueueReporting) that wake up randomly and spike disk/CPU usage mid-game.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Only disables diagnostic and customer-experience tasks. Does not touch Windows Update, Defender scans, or anti-cheat tasks; fully reversible.";
    }
    Category category() const override { return Category::ServicesTasks; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
