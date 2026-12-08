#include "tweaks/wer_etw_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
constexpr const wchar_t* kEtwLoggers[] = {
    L"SYSTEM\\CurrentControlSet\\Control\\WMI\\Autologger\\AutoLogger-Diagtrack-Listener",
    L"SYSTEM\\CurrentControlSet\\Control\\WMI\\Autologger\\DiagLog",
    L"SYSTEM\\CurrentControlSet\\Control\\WMI\\Autologger\\SQMLogger",
    L"SYSTEM\\CurrentControlSet\\Control\\WMI\\Autologger\\WdiContextLog"
};

constexpr wchar_t kWerKey[] = L"SOFTWARE\\Microsoft\\Windows\\Windows Error Reporting";
} // namespace

TweakState WerEtwAutoLoggerTweak::inspect(std::wstring& detail_out) {
    size_t present = 0;
    size_t disabled = 0;
    for (const wchar_t* k : kEtwLoggers) {
        auto v = reg::read_dword(HKEY_LOCAL_MACHINE, k, L"Start");
        if (!v) continue;
        ++present;
        if (*v == 0) ++disabled;
    }
    auto wer = reg::read_dword(HKEY_LOCAL_MACHINE, kWerKey, L"Disabled");
    bool wer_off = (wer && *wer == 1);

    detail_out = std::to_wstring(disabled) + L"/" + std::to_wstring(present) + L" ETW loggers off | WER " +
                 (wer_off ? L"Disabled" : L"Default");
    if (disabled == present && wer_off) return TweakState::Applied;
    if (disabled > 0 || wer_off) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult WerEtwAutoLoggerTweak::apply(SnapshotManager& snap) {
    size_t ok = 0;
    for (const wchar_t* k : kEtwLoggers) {
        if (!reg::read_dword(HKEY_LOCAL_MACHINE, k, L"Start").has_value()) continue;
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, k, L"Start");
        if (reg::write_dword(HKEY_LOCAL_MACHINE, k, L"Start", 0) == ERROR_SUCCESS) ++ok;
    }
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kWerKey, L"Disabled");
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kWerKey, L"DontShowUI");
    reg::write_dword(HKEY_LOCAL_MACHINE, kWerKey, L"Disabled", 1);
    reg::write_dword(HKEY_LOCAL_MACHINE, kWerKey, L"DontShowUI", 1);

    return {true, true, L"Disabled " + std::to_wstring(ok) + L" ETW telemetry AutoLogger(s) and Windows Error Reporting (reboot required)"};
}

TweakResult WerEtwAutoLoggerTweak::revert(SnapshotManager& snap) {
    for (const wchar_t* k : kEtwLoggers) {
        auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, k, L"Start");
        if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, k, L"Start", rec->dword_val);
    }
    for (const wchar_t* v : {L"Disabled", L"DontShowUI"}) {
        auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, kWerKey, v);
        if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, kWerKey, v, rec->dword_val);
        else reg::delete_value(HKEY_LOCAL_MACHINE, kWerKey, v);
    }
    return {true, true, L"Restored ETW AutoLogger and WER defaults (reboot required)"};
}

} // namespace maxopt
