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
    Category category() const override { return Category::Services; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
