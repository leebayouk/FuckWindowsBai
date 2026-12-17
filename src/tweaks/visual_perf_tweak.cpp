#include "tweaks/visual_perf_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
constexpr wchar_t kVfxKey[]   = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\VisualEffects";
constexpr wchar_t kAdvKey[]   = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced";
constexpr wchar_t kWinMet[]   = L"Control Panel\\Desktop\\WindowMetrics";
constexpr wchar_t kDesktop[]  = L"Control Panel\\Desktop";
} // namespace

TweakState VisualPerfPresetTweak::inspect(std::wstring& detail_out) {
    int hits = 0;
    if (auto v = reg::read_dword(HKEY_CURRENT_USER, kVfxKey, L"VisualFXSetting"); v && *v == 3) ++hits;
    if (auto v = reg::read_string(HKEY_CURRENT_USER, kWinMet, L"MinAnimate"); v && *v == L"0") ++hits;
    if (auto v = reg::read_dword(HKEY_CURRENT_USER, kAdvKey, L"ListviewShadow"); v && *v == 0) ++hits;

    detail_out = std::to_wstring(hits) + L"/3 visual performance rules active (ClearType preserved)";
    if (hits == 3) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult VisualPerfPresetTweak::apply(SnapshotManager& snap) {
    snap.record_reg_dword(HKEY_CURRENT_USER, kVfxKey, L"VisualFXSetting");
    snap.record_reg_string(HKEY_CURRENT_USER, kWinMet, L"MinAnimate");
    snap.record_reg_dword(HKEY_CURRENT_USER, kAdvKey, L"ListviewShadow");
    snap.record_reg_dword(HKEY_CURRENT_USER, kAdvKey, L"ListviewAlphaSelect");
    snap.record_reg_dword(HKEY_CURRENT_USER, kAdvKey, L"IconsOnly");
    snap.record_reg_string(HKEY_CURRENT_USER, kDesktop, L"FontSmoothing");

    reg::write_dword(HKEY_CURRENT_USER, kVfxKey, L"VisualFXSetting", 3);
    reg::write_string(HKEY_CURRENT_USER, kWinMet, L"MinAnimate", L"0");
    reg::write_dword(HKEY_CURRENT_USER, kAdvKey, L"ListviewShadow", 0);
    reg::write_dword(HKEY_CURRENT_USER, kAdvKey, L"ListviewAlphaSelect", 0);
    reg::write_dword(HKEY_CURRENT_USER, kAdvKey, L"IconsOnly", 0);
    reg::write_string(HKEY_CURRENT_USER, kDesktop, L"FontSmoothing", L"2");

    ANIMATIONINFO ai{sizeof(ai), 0};
    SystemParametersInfoW(SPI_SETANIMATION, sizeof(ai), &ai, SPIF_SENDCHANGE);
    SystemParametersInfoW(SPI_SETCOMBOBOXANIMATION, 0, reinterpret_cast<PVOID>(FALSE), SPIF_SENDCHANGE);
    SystemParametersInfoW(SPI_SETTOOLTIPANIMATION, 0, reinterpret_cast<PVOID>(FALSE), SPIF_SENDCHANGE);
    SystemParametersInfoW(SPI_SETSELECTIONFADE, 0, reinterpret_cast<PVOID>(FALSE), SPIF_SENDCHANGE);
    SystemParametersInfoW(SPI_SETMENUANIMATION, 0, reinterpret_cast<PVOID>(FALSE), SPIF_SENDCHANGE);
    SystemParametersInfoW(SPI_SETCLIENTAREAANIMATION, 0, reinterpret_cast<PVOID>(FALSE), SPIF_SENDCHANGE);

    return {true, false, L"Applied Visual Effects Gaming Preset (animations off, ClearType & thumbnails ON)"};
}

TweakResult VisualPerfPresetTweak::revert(SnapshotManager& snap) {
    auto restore_dw = [&](const wchar_t* key, const wchar_t* val, DWORD fb) {
        auto rec = snap.find_reg(HKEY_CURRENT_USER, key, val);
        reg::write_dword(HKEY_CURRENT_USER, key, val, (rec && rec->existed) ? rec->dword_val : fb);
    };
    restore_dw(kVfxKey, L"VisualFXSetting", 0);
    restore_dw(kAdvKey, L"ListviewShadow", 1);
    restore_dw(kAdvKey, L"ListviewAlphaSelect", 1);
    if (auto rec = snap.find_reg(HKEY_CURRENT_USER, kWinMet, L"MinAnimate"); rec && rec->existed) {
        reg::write_string(HKEY_CURRENT_USER, kWinMet, L"MinAnimate", rec->str_val);
    } else {
        reg::write_string(HKEY_CURRENT_USER, kWinMet, L"MinAnimate", L"1");
    }

    ANIMATIONINFO ai{sizeof(ai), 1};
    SystemParametersInfoW(SPI_SETANIMATION, sizeof(ai), &ai, SPIF_SENDCHANGE);
    SystemParametersInfoW(SPI_SETCOMBOBOXANIMATION, 0, reinterpret_cast<PVOID>(TRUE), SPIF_SENDCHANGE);
    SystemParametersInfoW(SPI_SETTOOLTIPANIMATION, 0, reinterpret_cast<PVOID>(TRUE), SPIF_SENDCHANGE);
    SystemParametersInfoW(SPI_SETSELECTIONFADE, 0, reinterpret_cast<PVOID>(TRUE), SPIF_SENDCHANGE);
    SystemParametersInfoW(SPI_SETMENUANIMATION, 0, reinterpret_cast<PVOID>(TRUE), SPIF_SENDCHANGE);
    SystemParametersInfoW(SPI_SETCLIENTAREAANIMATION, 0, reinterpret_cast<PVOID>(TRUE), SPIF_SENDCHANGE);
    return {true, false, L"Restored default Windows visual animations"};
}

} // namespace maxopt
