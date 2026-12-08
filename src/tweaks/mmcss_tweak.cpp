#include "tweaks/mmcss_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
constexpr wchar_t kSysProfile[] = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile";
constexpr wchar_t kGamesTask[]  = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\\Tasks\\Games";
} // namespace

TweakState MmcssTweak::inspect(std::wstring& detail_out) {
    auto net = reg::read_dword(HKEY_LOCAL_MACHINE, kSysProfile, L"NetworkThrottlingIndex");
    auto resp = reg::read_dword(HKEY_LOCAL_MACHINE, kSysProfile, L"SystemResponsiveness");
    auto gpu = reg::read_dword(HKEY_LOCAL_MACHINE, kGamesTask, L"GPU Priority");
    auto prio = reg::read_dword(HKEY_LOCAL_MACHINE, kGamesTask, L"Priority");

    int hits = 0;
    if (net && *net == 0xFFFFFFFF) ++hits;
    if (resp && *resp == 10) ++hits;
    if (gpu && *gpu == 8) ++hits;
    if (prio && *prio == 6) ++hits;

    if (hits == 4) {
        detail_out = L"MMCSS tuned (NetThrottle disabled, GPU=8, Priority=6)";
        return TweakState::Applied;
    }
    if (hits > 0) {
        detail_out = std::to_wstring(hits) + L"/4 MMCSS parameters tuned";
        return TweakState::Partial;
    }
    detail_out = L"Windows default MMCSS profile";
    return TweakState::Default;
}

TweakResult MmcssTweak::apply(SnapshotManager& snap) {
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kSysProfile, L"NetworkThrottlingIndex");
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kSysProfile, L"SystemResponsiveness");
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kGamesTask, L"GPU Priority");
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kGamesTask, L"Priority");
    snap.record_reg_string(HKEY_LOCAL_MACHINE, kGamesTask, L"Scheduling Category");
    snap.record_reg_string(HKEY_LOCAL_MACHINE, kGamesTask, L"SFIO Priority");

    LONG rc = reg::write_dword(HKEY_LOCAL_MACHINE, kSysProfile, L"NetworkThrottlingIndex", 0xFFFFFFFF);
    if (rc != ERROR_SUCCESS) return {false, false, L"MMCSS write failed: " + reg::format_win32_error(rc)};

    reg::write_dword(HKEY_LOCAL_MACHINE, kSysProfile, L"SystemResponsiveness", 10);
    reg::write_dword(HKEY_LOCAL_MACHINE, kGamesTask, L"GPU Priority", 8);
    reg::write_dword(HKEY_LOCAL_MACHINE, kGamesTask, L"Priority", 6);
    reg::write_string(HKEY_LOCAL_MACHINE, kGamesTask, L"Scheduling Category", L"High");
    reg::write_string(HKEY_LOCAL_MACHINE, kGamesTask, L"SFIO Priority", L"High");

    return {true, true, L"MMCSS gaming priorities applied (reboot recommended)"};
}

TweakResult MmcssTweak::revert(SnapshotManager& snap) {
    auto restore_dw = [&](const wchar_t* sub, const wchar_t* name, DWORD fallback) {
        auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, sub, name);
        if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, sub, name, rec->dword_val);
        else reg::write_dword(HKEY_LOCAL_MACHINE, sub, name, fallback);
    };
    auto restore_sz = [&](const wchar_t* sub, const wchar_t* name, const wchar_t* fallback) {
        auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, sub, name);
        if (rec && rec->existed) reg::write_string(HKEY_LOCAL_MACHINE, sub, name, rec->str_val);
        else reg::write_string(HKEY_LOCAL_MACHINE, sub, name, fallback);
    };

    restore_dw(kSysProfile, L"NetworkThrottlingIndex", 10);
    restore_dw(kSysProfile, L"SystemResponsiveness", 20);
    restore_dw(kGamesTask, L"GPU Priority", 8);
    restore_dw(kGamesTask, L"Priority", 2);
    restore_sz(kGamesTask, L"Scheduling Category", L"Medium");
    restore_sz(kGamesTask, L"SFIO Priority", L"Normal");

    return {true, true, L"MMCSS settings restored to defaults"};
}

} // namespace maxopt
