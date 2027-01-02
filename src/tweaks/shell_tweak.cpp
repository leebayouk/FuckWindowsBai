#include "tweaks/shell_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
struct DwordPolicy {
    HKEY root;
    const wchar_t* subkey;
    const wchar_t* value;
    DWORD target;
};

const DwordPolicy kPolicies[] = {
    {HKEY_CURRENT_USER,  L"Software\\Microsoft\\GameBar", L"AutoGameModeEnabled", 1},
    {HKEY_CURRENT_USER,  L"System\\GameConfigStore", L"GameDVR_Enabled", 0},
    {HKEY_CURRENT_USER,  L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\GameDVR", L"AppCaptureEnabled", 0},
    {HKEY_CURRENT_USER,  L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\GameDVR", L"HistoricalCaptureEnabled", 0},
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\GameDVR", L"AllowGameDVR", 0},
    {HKEY_CURRENT_USER,  L"Software\\Policies\\Microsoft\\Windows\\WindowsCopilot", L"TurnOffWindowsCopilot", 1},
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Dsh", L"AllowNewsAndInterests", 0},
    {HKEY_CURRENT_USER,  L"Software\\Policies\\Microsoft\\Windows\\Explorer", L"DisableSearchBoxSuggestions", 1},
    {HKEY_CURRENT_USER,  L"Software\\Microsoft\\Windows\\CurrentVersion\\Search", L"BingSearchEnabled", 0},
    {HKEY_CURRENT_USER,  L"Software\\Microsoft\\Windows\\CurrentVersion\\Search", L"CortanaConsent", 0},
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\DeliveryOptimization", L"DODownloadMode", 0},
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\DataCollection", L"AllowTelemetry", 0}
};
} // namespace

TweakState ShellDebloatTweak::inspect(std::wstring& detail_out) {
    size_t hits = 0;
    constexpr size_t total = sizeof(kPolicies) / sizeof(kPolicies[0]);
    for (const auto& p : kPolicies) {
        auto v = reg::read_dword(p.root, p.subkey, p.value);
        if (v && *v == p.target) ++hits;
    }
    detail_out = std::to_wstring(hits) + L"/" + std::to_wstring(total) + L" shell & telemetry policies applied";
    if (hits == total) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult ShellDebloatTweak::apply(SnapshotManager& snap) {
    size_t ok_count = 0;
    for (const auto& p : kPolicies) {
        snap.record_reg_dword(p.root, p.subkey, p.value);
        if (reg::write_dword(p.root, p.subkey, p.value, p.target) == ERROR_SUCCESS) {
            ++ok_count;
        }
    }
    return {ok_count > 0, false, L"Applied " + std::to_wstring(ok_count) + L" shell/telemetry policies (Game Mode kept ON)"};
}

TweakResult ShellDebloatTweak::revert(SnapshotManager& snap) {
    size_t restored = 0;
    for (const auto& p : kPolicies) {
        auto rec = snap.find_reg(p.root, p.subkey, p.value);
        if (rec && rec->existed) {
            reg::write_dword(p.root, p.subkey, p.value, rec->dword_val);
        } else {
            reg::delete_value(p.root, p.subkey, p.value);
        }
        ++restored;
    }
    return {true, false, L"Reverted " + std::to_wstring(restored) + L" shell policies"};
}

} // namespace maxopt
