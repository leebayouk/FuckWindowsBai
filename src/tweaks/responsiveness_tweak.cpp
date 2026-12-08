#include "tweaks/responsiveness_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
struct RespStrRule {
    HKEY root;
    const wchar_t* subkey;
    const wchar_t* value;
    const wchar_t* target;
    const wchar_t* fallback;
};

const RespStrRule kRespRules[] = {
    {HKEY_CURRENT_USER,  L"Control Panel\\Accessibility\\StickyKeys",        L"Flags",                    L"506",  L"510"},
    {HKEY_CURRENT_USER,  L"Control Panel\\Accessibility\\ToggleKeys",        L"Flags",                    L"58",   L"62"},
    {HKEY_CURRENT_USER,  L"Control Panel\\Accessibility\\Keyboard Response", L"Flags",                    L"122",  L"126"},
    {HKEY_CURRENT_USER,  L"Control Panel\\Desktop",                          L"AutoEndTasks",             L"1",    L"0"},
    {HKEY_CURRENT_USER,  L"Control Panel\\Desktop",                          L"HungAppTimeout",           L"1000", L"5000"},
    {HKEY_CURRENT_USER,  L"Control Panel\\Desktop",                          L"WaitToKillAppTimeout",     L"2000", L"20000"},
    {HKEY_CURRENT_USER,  L"Control Panel\\Desktop",                          L"LowLevelHooksTimeout",     L"1000", L"5000"},
    {HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control",              L"WaitToKillServiceTimeout", L"2000", L"5000"}
};
} // namespace

TweakState WinResponsivenessTweak::inspect(std::wstring& detail_out) {
    size_t hits = 0;
    constexpr size_t total = sizeof(kRespRules) / sizeof(kRespRules[0]);
    for (const auto& r : kRespRules) {
        auto v = reg::read_string(r.root, r.subkey, r.value);
        if (v && *v == r.target) ++hits;
    }
    detail_out = std::to_wstring(hits) + L"/" + std::to_wstring(total) + L" accessibility traps & shutdown timeouts tuned";
    if (hits == total) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult WinResponsivenessTweak::apply(SnapshotManager& snap) {
    size_t ok = 0;
    for (const auto& r : kRespRules) {
        snap.record_reg_string(r.root, r.subkey, r.value);
        if (reg::write_string(r.root, r.subkey, r.value, r.target) == ERROR_SUCCESS) ++ok;
    }
    return {ok > 0, false, L"Disabled StickyKeys/FilterKeys traps & tuned fast shutdown (" + std::to_wstring(ok) + L"/8 keys)"};
}

TweakResult WinResponsivenessTweak::revert(SnapshotManager& snap) {
    for (const auto& r : kRespRules) {
        auto rec = snap.find_reg(r.root, r.subkey, r.value);
        reg::write_string(r.root, r.subkey, r.value, (rec && rec->existed) ? rec->str_val : r.fallback);
    }
    return {true, false, L"Restored default Accessibility flags and shutdown timeouts"};
}

} // namespace maxopt
