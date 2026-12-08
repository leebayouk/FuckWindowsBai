#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class WerEtwAutoLoggerTweak : public ITweak {
public:
    std::wstring id() const override { return L"wer_etw_autologgers"; }
    std::wstring name() const override { return L"Disable ETW Telemetry AutoLoggers & Error Reporting"; }
    std::wstring description() const override {
        return L"Stops hidden kernel ETW telemetry tracers (Diagtrack-Listener, DiagLog, SQMLogger, WdiContextLog) and WER UI/dumps.";
    }
    std::wstring what_it_does() const override {
        return L"Sets Start=0 on 4 background ETW AutoLogger sessions under HKLM\\SYSTEM\\CurrentControlSet\\Control\\WMI\\Autologger (AutoLogger-Diagtrack-Listener, DiagLog, SQMLogger, WdiContextLog) that keep logging even when DiagTrack is disabled, and sets Windows Error Reporting Disabled=1 and DontShowUI=1.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot. Stops 4 hidden kernel ETW telemetry AutoLogger sessions (Diagtrack-Listener, DiagLog, SQMLogger, WdiContextLog) that keep logging to disk even after DiagTrack is disabled, and turns off Windows Error Reporting popups and dumps.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores Start values on the 4 ETW AutoLoggers and reverts Windows Error Reporting policies from your snapshot after reboot.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Never touches EventLog, Security, or Defender AutoLoggers. Cuts silent background disk writes and kernel tracing overhead; reboot required and fully reversible.";
    }
    Category category() const override { return Category::ServicesTasks; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
