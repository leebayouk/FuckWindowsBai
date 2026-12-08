#include "tweaks/cpu_mitigation_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

#include <powrprof.h>

namespace maxopt {

namespace {
constexpr wchar_t kMmKey[] = L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management";
constexpr GUID kSubProc    = {0x54533251, 0x82be, 0x4824, {0x96, 0xc1, 0x47, 0xb6, 0x0b, 0x74, 0x0d, 0x00}};
constexpr GUID kIdleDis    = {0x5d76a2ca, 0xe8c0, 0x402f, {0xa1, 0x33, 0x21, 0x58, 0x49, 0x2d, 0x58, 0xad}};
} // namespace

TweakState CpuMitigationsTweak::inspect(std::wstring& detail_out) {
    auto o = reg::read_dword(HKEY_LOCAL_MACHINE, kMmKey, L"FeatureSettingsOverride");
    auto m = reg::read_dword(HKEY_LOCAL_MACHINE, kMmKey, L"FeatureSettingsOverrideMask");
    if (o && *o == 3 && m && *m == 3) {
        detail_out = L"Spectre/Meltdown software mitigations disabled";
        return TweakState::Applied;
    }
    detail_out = L"Default Windows CPU mitigations active";
    return TweakState::Default;
}

TweakResult CpuMitigationsTweak::apply(SnapshotManager& snap) {
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kMmKey, L"FeatureSettingsOverride");
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kMmKey, L"FeatureSettingsOverrideMask");
    reg::write_dword(HKEY_LOCAL_MACHINE, kMmKey, L"FeatureSettingsOverride", 3);
    reg::write_dword(HKEY_LOCAL_MACHINE, kMmKey, L"FeatureSettingsOverrideMask", 3);
    return {true, true, L"Disabled CPU Spectre/Meltdown software mitigations (reboot required)"};
}

TweakResult CpuMitigationsTweak::revert(SnapshotManager& snap) {
    for (const wchar_t* v : {L"FeatureSettingsOverride", L"FeatureSettingsOverrideMask"}) {
        auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, kMmKey, v);
        if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, kMmKey, v, rec->dword_val);
        else reg::delete_value(HKEY_LOCAL_MACHINE, kMmKey, v);
    }
    return {true, true, L"Restored default Windows CPU mitigations (reboot required)"};
}

TweakState CpuIdleDisableTweak::inspect(std::wstring& detail_out) {
    GUID* active = nullptr;
    if (PowerGetActiveScheme(nullptr, &active) != ERROR_SUCCESS || !active) {
        detail_out = L"Could not query active power scheme";
        return TweakState::Default;
    }
    DWORD val = 0;
    DWORD rc = PowerReadACValueIndex(nullptr, active, &kSubProc, &kIdleDis, &val);
    LocalFree(active);
    if (rc == ERROR_SUCCESS && val == 1) {
        detail_out = L"CPU Idle Disabled (100% C0 Benchmark Mode)";
        return TweakState::Applied;
    }
    detail_out = L"Normal CPU C-States enabled";
    return TweakState::Default;
}

TweakResult CpuIdleDisableTweak::apply(SnapshotManager&) {
    GUID* active = nullptr;
    if (PowerGetActiveScheme(nullptr, &active) != ERROR_SUCCESS || !active) {
        return {false, false, L"PowerGetActiveScheme failed"};
    }
    DWORD rc = PowerWriteACValueIndex(nullptr, active, &kSubProc, &kIdleDis, 1);
    PowerSetActiveScheme(nullptr, active);
    LocalFree(active);
    if (rc != ERROR_SUCCESS) return {false, false, L"PowerWriteACValueIndex failed: " + reg::format_win32_error(rc)};
    return {true, false, L"Disabled CPU C-States (IDLEDISABLE=1) on active power plan"};
}

TweakResult CpuIdleDisableTweak::revert(SnapshotManager&) {
    GUID* active = nullptr;
    if (PowerGetActiveScheme(nullptr, &active) != ERROR_SUCCESS || !active) {
        return {false, false, L"PowerGetActiveScheme failed"};
    }
    PowerWriteACValueIndex(nullptr, active, &kSubProc, &kIdleDis, 0);
    PowerSetActiveScheme(nullptr, active);
    LocalFree(active);
    return {true, false, L"Re-enabled normal CPU C-States (IDLEDISABLE=0)"};
}

} // namespace maxopt
