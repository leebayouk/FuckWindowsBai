#include "tweaks/visual_edge_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
struct DwordRule {
    HKEY root;
    const wchar_t* subkey;
    const wchar_t* value;
    DWORD target;
};

const DwordRule kRules[] = {
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Edge", L"StartupBoostEnabled", 0},
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Edge", L"BackgroundModeEnabled", 0},
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\OneDrive", L"DisableFileSyncNGSC", 1},
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\CloudContent", L"DisableWindowsConsumerFeatures", 1},
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\CloudContent", L"DisableSoftLanding", 1},
    {HKEY_CURRENT_USER,  L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"EnableTransparency", 0},
    {HKEY_CURRENT_USER,  L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"TaskbarAnimations", 0},
    {HKEY_CURRENT_USER,  L"Software\\Microsoft\\Windows\\CurrentVersion\\SearchSettings", L"IsDynamicSearchBoxEnabled", 0}
};
} // namespace

TweakState EdgeOneDriveVisualTweak::inspect(std::wstring& detail_out) {
    size_t hits = 0;
    constexpr size_t total = sizeof(kRules) / sizeof(kRules[0]);
    for (const auto& r : kRules) {
        auto v = reg::read_dword(r.root, r.subkey, r.value);
        if (v && *v == r.target) ++hits;
    }
    detail_out = std::to_wstring(hits) + L"/" + std::to_wstring(total) + L" Edge/OneDrive/UI policies applied";
    if (hits == total) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult EdgeOneDriveVisualTweak::apply(SnapshotManager& snap) {
    size_t ok = 0;
    for (const auto& r : kRules) {
        snap.record_reg_dword(r.root, r.subkey, r.value);
        if (reg::write_dword(r.root, r.subkey, r.value, r.target) == ERROR_SUCCESS) ++ok;
    }
    return {ok > 0, false, L"Applied " + std::to_wstring(ok) + L" Edge/OneDrive/UI policies"};
}

TweakResult EdgeOneDriveVisualTweak::revert(SnapshotManager& snap) {
    size_t restored = 0;
    for (const auto& r : kRules) {
        auto rec = snap.find_reg(r.root, r.subkey, r.value);
        if (rec && rec->existed) {
            reg::write_dword(r.root, r.subkey, r.value, rec->dword_val);
        } else {
            reg::delete_value(r.root, r.subkey, r.value);
        }
        ++restored;
    }
    return {true, false, L"Reverted " + std::to_wstring(restored) + L" Edge/OneDrive/UI policies"};
}

} // namespace maxopt
