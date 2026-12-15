#include "tweaks/modern_gaming_tweak.hpp"
#include "core/pure_logic.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
constexpr wchar_t kDxPrefsKey[] = L"Software\\Microsoft\\DirectX\\UserGpuPreferences";
constexpr wchar_t kDxGlobalVal[] = L"DirectXUserGlobalSettings";

constexpr wchar_t kWinAiPol[] = L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsAI";
constexpr wchar_t kStateKey[] = L"SOFTWARE\\FuckWindowsBai";
constexpr wchar_t kTcpStateVal[] = L"TcpModernCongestion";

bool run_hidden_netsh(const std::wstring& args) {
    std::wstring cmd = L"netsh.exe " + args;
    STARTUPINFOW si{sizeof(si)};
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    UniqueHandle hp(pi.hProcess), ht(pi.hThread);
    WaitForSingleObject(hp.h, 15000);
    DWORD code = 1;
    GetExitCodeProcess(hp.h, &code);
    return code == 0;
}
} // namespace

// ===================== 1. DirectXWindowedVrrTweak =====================

TweakState DirectXWindowedVrrTweak::inspect(std::wstring& detail_out) {
    auto raw = reg::read_string(HKEY_CURRENT_USER, kDxPrefsKey, kDxGlobalVal).value_or(L"");
    auto swap = logic::read_semicolon_kv(raw, L"SwapEffectUpgradeEnable");
    auto vrr  = logic::read_semicolon_kv(raw, L"VRROptimizeEnable");

    int hits = 0;
    if (swap && *swap == L"1") ++hits;
    if (vrr && *vrr == L"1") ++hits;

    detail_out = std::to_wstring(hits) + L"/2 DirectX Flip-Model & VRR flags enabled";
    if (hits == 2) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult DirectXWindowedVrrTweak::apply(SnapshotManager& snap) {
    snap.record_reg_string(HKEY_CURRENT_USER, kDxPrefsKey, kDxGlobalVal);
    std::wstring cur = reg::read_string(HKEY_CURRENT_USER, kDxPrefsKey, kDxGlobalVal).value_or(L"");
    cur = logic::patch_semicolon_kv(cur, L"SwapEffectUpgradeEnable", L"1");
    cur = logic::patch_semicolon_kv(cur, L"VRROptimizeEnable", L"1");

    LONG rc = reg::write_string(HKEY_CURRENT_USER, kDxPrefsKey, kDxGlobalVal, cur);
    if (rc != ERROR_SUCCESS) {
        return {false, false, L"DirectXUserGlobalSettings write failed: " + reg::format_win32_error(static_cast<DWORD>(rc))};
    }
    return {true, false, L"Enabled DirectX Windowed Flip-Model & VRR optimization (restart games to apply)"};
}

TweakResult DirectXWindowedVrrTweak::revert(SnapshotManager& snap) {
    auto rec = snap.find_reg(HKEY_CURRENT_USER, kDxPrefsKey, kDxGlobalVal);
    if (rec && rec->existed) {
        reg::write_string(HKEY_CURRENT_USER, kDxPrefsKey, kDxGlobalVal, rec->str_val);
    } else {
        std::wstring cur = reg::read_string(HKEY_CURRENT_USER, kDxPrefsKey, kDxGlobalVal).value_or(L"");
        if (!cur.empty()) {
            cur = logic::patch_semicolon_kv(cur, L"SwapEffectUpgradeEnable", L"0");
            cur = logic::patch_semicolon_kv(cur, L"VRROptimizeEnable", L"0");
            reg::write_string(HKEY_CURRENT_USER, kDxPrefsKey, kDxGlobalVal, cur);
        }
    }
    return {true, false, L"Restored DirectX Windowed & VRR settings"};
}

// ===================== 2. WindowsRecallAiDisableTweak =====================

TweakState WindowsRecallAiDisableTweak::inspect(std::wstring& detail_out) {
    int hits = 0;
    if (auto v = reg::read_dword(HKEY_LOCAL_MACHINE, kWinAiPol, L"AllowRecallEnablement"); v && *v == 0) ++hits;
    if (auto v = reg::read_dword(HKEY_LOCAL_MACHINE, kWinAiPol, L"DisableAIDataAnalysis"); v && *v == 1) ++hits;
    if (auto v = reg::read_dword(HKEY_CURRENT_USER,  kWinAiPol, L"DisableAIDataAnalysis"); v && *v == 1) ++hits;

    detail_out = std::to_wstring(hits) + L"/3 Windows Recall AI block policies set";
    if (hits == 3) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult WindowsRecallAiDisableTweak::apply(SnapshotManager& snap) {
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kWinAiPol, L"AllowRecallEnablement");
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kWinAiPol, L"DisableAIDataAnalysis");
    snap.record_reg_dword(HKEY_CURRENT_USER,  kWinAiPol, L"DisableAIDataAnalysis");

    int ok = 0;
    if (reg::write_dword(HKEY_LOCAL_MACHINE, kWinAiPol, L"AllowRecallEnablement", 0) == ERROR_SUCCESS) ++ok;
    if (reg::write_dword(HKEY_LOCAL_MACHINE, kWinAiPol, L"DisableAIDataAnalysis", 1) == ERROR_SUCCESS) ++ok;
    if (reg::write_dword(HKEY_CURRENT_USER,  kWinAiPol, L"DisableAIDataAnalysis", 1) == ERROR_SUCCESS) ++ok;

    return {ok > 0, true, L"Disabled Windows Recall AI & background analysis (" + std::to_wstring(ok) + L"/3 policies; reboot recommended)"};
}

TweakResult WindowsRecallAiDisableTweak::revert(SnapshotManager& snap) {
    auto restore = [&](HKEY root, const wchar_t* val) {
        auto rec = snap.find_reg(root, kWinAiPol, val);
        if (rec && rec->existed) reg::write_dword(root, kWinAiPol, val, rec->dword_val);
        else reg::delete_value(root, kWinAiPol, val);
    };
    restore(HKEY_LOCAL_MACHINE, L"AllowRecallEnablement");
    restore(HKEY_LOCAL_MACHINE, L"DisableAIDataAnalysis");
    restore(HKEY_CURRENT_USER,  L"DisableAIDataAnalysis");
    return {true, true, L"Restored Windows Recall AI policy defaults (reboot recommended)"};
}

// ===================== 3. TcpModernCongestionTweak =====================

TweakState TcpModernCongestionTweak::inspect(std::wstring& detail_out) {
    auto mode = reg::read_string(HKEY_LOCAL_MACHINE, kStateKey, kTcpStateVal);
    if (mode && !mode->empty()) {
        detail_out = L"Active: " + *mode + L" + AutoTuning Normal + FastOpen";
        return TweakState::Applied;
    }
    detail_out = L"Stock Windows TCP congestion profile";
    return TweakState::Default;
}

TweakResult TcpModernCongestionTweak::apply(SnapshotManager&) {
    run_hidden_netsh(L"int tcp set global autotuninglevel=normal");
    run_hidden_netsh(L"int tcp set global fastopen=enabled");

    bool bbr2_ok = run_hidden_netsh(L"int tcp set supplemental Template=Internet CongestionProvider=bbr2");
    if (bbr2_ok) {
        run_hidden_netsh(L"int tcp set supplemental Template=InternetCustom CongestionProvider=bbr2");
        reg::write_string(HKEY_LOCAL_MACHINE, kStateKey, kTcpStateVal, L"BBR2");
        return {true, false, L"Enabled BBR2 congestion control, AutoTuning Normal & TCP Fast Open (full download speed preserved)"};
    }

    bool cubic_ok = run_hidden_netsh(L"int tcp set supplemental Template=Internet CongestionProvider=cubic");
    run_hidden_netsh(L"int tcp set supplemental Template=InternetCustom CongestionProvider=cubic");
    reg::write_string(HKEY_LOCAL_MACHINE, kStateKey, kTcpStateVal, L"CUBIC");
    return {cubic_ok, false, L"Enabled CUBIC congestion control, AutoTuning Normal & TCP Fast Open (BBR2 unavailable on this OS build)"};
}

TweakResult TcpModernCongestionTweak::revert(SnapshotManager&) {
    run_hidden_netsh(L"int tcp set global autotuninglevel=normal");
    run_hidden_netsh(L"int tcp set global fastopen=default");
    run_hidden_netsh(L"int tcp set supplemental Template=Internet CongestionProvider=cubic");
    run_hidden_netsh(L"int tcp set supplemental Template=InternetCustom CongestionProvider=cubic");
    reg::delete_value(HKEY_LOCAL_MACHINE, kStateKey, kTcpStateVal);
    return {true, false, L"Restored default Windows TCP congestion control & Auto-Tuning"};
}


// ===================== 4. BackgroundAppsDisableTweak =====================

namespace {
constexpr wchar_t kBgUserKey[]   = L"Software\\Microsoft\\Windows\\CurrentVersion\\BackgroundAccessApplications";
constexpr wchar_t kBgSearchKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Search";
constexpr wchar_t kBgPolKey[]    = L"SOFTWARE\\Policies\\Microsoft\\Windows\\AppPrivacy";

constexpr wchar_t kFastBootKey[] = L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Power";

constexpr wchar_t kDevGuardKey[] = L"SYSTEM\\CurrentControlSet\\Control\\DeviceGuard";
constexpr wchar_t kHvciKey[]     = L"SYSTEM\\CurrentControlSet\\Control\\DeviceGuard\\Scenarios\\HypervisorEnforcedCodeIntegrity";
} // namespace

TweakState BackgroundAppsDisableTweak::inspect(std::wstring& detail_out) {
    int hits = 0;
    if (auto v = reg::read_dword(HKEY_CURRENT_USER,  kBgUserKey,   L"GlobalUserDisabled");        v && *v == 1) ++hits;
    if (auto v = reg::read_dword(HKEY_CURRENT_USER,  kBgSearchKey, L"BackgroundAppGlobalToggle"); v && *v == 0) ++hits;
    if (auto v = reg::read_dword(HKEY_LOCAL_MACHINE, kBgPolKey,    L"LetAppsRunInBackground");    v && *v == 2) ++hits;

    detail_out = std::to_wstring(hits) + L"/3 UWP background app blocks active";
    if (hits == 3) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult BackgroundAppsDisableTweak::apply(SnapshotManager& snap) {
    snap.record_reg_dword(HKEY_CURRENT_USER,  kBgUserKey,   L"GlobalUserDisabled");
    snap.record_reg_dword(HKEY_CURRENT_USER,  kBgSearchKey, L"BackgroundAppGlobalToggle");
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kBgPolKey,    L"LetAppsRunInBackground");

    int ok = 0;
    if (reg::write_dword(HKEY_CURRENT_USER,  kBgUserKey,   L"GlobalUserDisabled",        1) == ERROR_SUCCESS) ++ok;
    if (reg::write_dword(HKEY_CURRENT_USER,  kBgSearchKey, L"BackgroundAppGlobalToggle", 0) == ERROR_SUCCESS) ++ok;
    if (reg::write_dword(HKEY_LOCAL_MACHINE, kBgPolKey,    L"LetAppsRunInBackground",    2) == ERROR_SUCCESS) ++ok;

    return {ok > 0, false, L"Disabled UWP/Store background apps globally (" + std::to_wstring(ok) + L"/3 keys set)"};
}

TweakResult BackgroundAppsDisableTweak::revert(SnapshotManager& snap) {
    auto restore = [&](HKEY root, const wchar_t* sub, const wchar_t* val, bool del_if_missing, DWORD fallback) {
        auto rec = snap.find_reg(root, sub, val);
        if (rec && rec->existed) reg::write_dword(root, sub, val, rec->dword_val);
        else if (del_if_missing) reg::delete_value(root, sub, val);
        else reg::write_dword(root, sub, val, fallback);
    };
    restore(HKEY_CURRENT_USER,  kBgUserKey,   L"GlobalUserDisabled",        false, 0);
    restore(HKEY_CURRENT_USER,  kBgSearchKey, L"BackgroundAppGlobalToggle", false, 1);
    restore(HKEY_LOCAL_MACHINE, kBgPolKey,    L"LetAppsRunInBackground",    true,  0);
    return {true, false, L"Restored default UWP background app permissions"};
}

// ===================== 5. FastStartupDisableTweak =====================

TweakState FastStartupDisableTweak::inspect(std::wstring& detail_out) {
    auto v = reg::read_dword(HKEY_LOCAL_MACHINE, kFastBootKey, L"HiberbootEnabled");
    if (v && *v == 0) {
        detail_out = L"Fast Startup OFF (clean kernel & driver boot on shutdown)";
        return TweakState::Applied;
    }
    detail_out = L"Windows Fast Startup is enabled (hybrid shutdown)";
    return TweakState::Default;
}

TweakResult FastStartupDisableTweak::apply(SnapshotManager& snap) {
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kFastBootKey, L"HiberbootEnabled");
    LONG rc = reg::write_dword(HKEY_LOCAL_MACHINE, kFastBootKey, L"HiberbootEnabled", 0);
    if (rc != ERROR_SUCCESS) {
        return {false, false, L"HiberbootEnabled write failed: " + reg::format_win32_error(static_cast<DWORD>(rc))};
    }
    return {true, false, L"Disabled Fast Startup (next shutdown will perform a clean kernel boot)"};
}

TweakResult FastStartupDisableTweak::revert(SnapshotManager& snap) {
    auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, kFastBootKey, L"HiberbootEnabled");
    DWORD val = (rec && rec->existed) ? rec->dword_val : 1;
    reg::write_dword(HKEY_LOCAL_MACHINE, kFastBootKey, L"HiberbootEnabled", val);
    return {true, false, L"Restored Windows Fast Startup setting"};
}

// ===================== 6. VbsHvciDisableTweak =====================

TweakState VbsHvciDisableTweak::inspect(std::wstring& detail_out) {
    auto vbs  = reg::read_dword(HKEY_LOCAL_MACHINE, kDevGuardKey, L"EnableVirtualizationBasedSecurity");
    auto hvci = reg::read_dword(HKEY_LOCAL_MACHINE, kHvciKey,     L"Enabled");
    int hits = 0;
    if (vbs && *vbs == 0) ++hits;
    if (hvci && *hvci == 0) ++hits;

    detail_out = std::to_wstring(hits) + L"/2 VBS & Memory Integrity (HVCI) disabled (Optional)";
    if (hits == 2) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult VbsHvciDisableTweak::apply(SnapshotManager& snap) {
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kDevGuardKey, L"EnableVirtualizationBasedSecurity");
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kHvciKey,     L"Enabled");

    int ok = 0;
    if (reg::write_dword(HKEY_LOCAL_MACHINE, kDevGuardKey, L"EnableVirtualizationBasedSecurity", 0) == ERROR_SUCCESS) ++ok;
    if (reg::write_dword(HKEY_LOCAL_MACHINE, kHvciKey,     L"Enabled", 0) == ERROR_SUCCESS) ++ok;

    return {ok > 0, true, L"Disabled VBS & Memory Integrity (HVCI) - Reboot required (note: Vanguard/FACEIT on Win11 may require HVCI)"};
}

TweakResult VbsHvciDisableTweak::revert(SnapshotManager& snap) {
    auto restore = [&](const wchar_t* sub, const wchar_t* val, DWORD fallback) {
        auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, sub, val);
        if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, sub, val, rec->dword_val);
        else reg::write_dword(HKEY_LOCAL_MACHINE, sub, val, fallback);
    };
    restore(kDevGuardKey, L"EnableVirtualizationBasedSecurity", 1);
    restore(kHvciKey,     L"Enabled", 1);
    return {true, true, L"Restored VBS & Memory Integrity (HVCI) - Reboot required"};
}

} // namespace maxopt
