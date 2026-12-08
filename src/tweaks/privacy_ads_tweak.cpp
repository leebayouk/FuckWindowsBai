#include "tweaks/privacy_ads_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
struct PrivRule {
    HKEY root;
    const wchar_t* subkey;
    const wchar_t* value;
    DWORD target;
};

const PrivRule kPrivRules[] = {
    {HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\AdvertisingInfo", L"Enabled", 0},
    {HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Privacy", L"TailoredExperiencesWithDiagnosticDataEnabled", 0},
    {HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"SilentInstalledAppsEnabled", 0},
    {HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"SystemPaneSuggestionsEnabled", 0},
    {HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"SoftLandingEnabled", 0},
    {HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"RotatingLockScreenOverlayEnabled", 0},
    {HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"SubscribedContent-338393Enabled", 0},
    {HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"SubscribedContent-353694Enabled", 0},
    {HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"SubscribedContent-353696Enabled", 0},
    {HKEY_CURRENT_USER, L"Software\\Microsoft\\InputPersonalization", L"RestrictImplicitTextCollection", 1},
    {HKEY_CURRENT_USER, L"Software\\Microsoft\\InputPersonalization", L"RestrictImplicitInkCollection", 1}
};
} // namespace

TweakState PrivacyAdsTweak::inspect(std::wstring& detail_out) {
    size_t hits = 0;
    constexpr size_t total = sizeof(kPrivRules) / sizeof(kPrivRules[0]);
    for (const auto& r : kPrivRules) {
        auto v = reg::read_dword(r.root, r.subkey, r.value);
        if (v && *v == r.target) ++hits;
    }
    detail_out = std::to_wstring(hits) + L"/" + std::to_wstring(total) + L" ad & privacy telemetry keys disabled";
    if (hits == total) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult PrivacyAdsTweak::apply(SnapshotManager& snap) {
    size_t ok = 0;
    for (const auto& r : kPrivRules) {
        snap.record_reg_dword(r.root, r.subkey, r.value);
        if (reg::write_dword(r.root, r.subkey, r.value, r.target) == ERROR_SUCCESS) ++ok;
    }
    return {ok > 0, false, L"Applied " + std::to_wstring(ok) + L"/11 Windows privacy, ad & Spotlight strip settings"};
}

TweakResult PrivacyAdsTweak::revert(SnapshotManager& snap) {
    size_t restored = 0;
    for (const auto& r : kPrivRules) {
        auto rec = snap.find_reg(r.root, r.subkey, r.value);
        if (rec && rec->existed) reg::write_dword(r.root, r.subkey, r.value, rec->dword_val);
        else reg::delete_value(r.root, r.subkey, r.value);
        ++restored;
    }
    return {true, false, L"Restored " + std::to_wstring(restored) + L" privacy & content-delivery settings"};
}

} // namespace maxopt
