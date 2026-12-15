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

} // namespace maxopt
