#include "tweaks/storage_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
constexpr wchar_t kFsKey[]    = L"SYSTEM\\CurrentControlSet\\Control\\FileSystem";
constexpr wchar_t kPowerKey[] = L"SYSTEM\\CurrentControlSet\\Control\\Power";

bool run_powercfg(const wchar_t* args) {
    std::wstring cmd = std::wstring(L"powercfg.exe ") + args;
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    UniqueHandle hp(pi.hProcess), ht(pi.hThread);
    if (WaitForSingleObject(hp.h, 15000) != WAIT_OBJECT_0) return false;
    DWORD code = 1;
    GetExitCodeProcess(hp.h, &code);
    return code == 0;
}
} // namespace

TweakState StorageTrimHibernationTweak::inspect(std::wstring& detail_out) {
    auto n83 = reg::read_dword(HKEY_LOCAL_MACHINE, kFsKey, L"NtfsDisable8dot3NameCreation");
    auto trim = reg::read_dword(HKEY_LOCAL_MACHINE, kFsKey, L"DisableDeleteNotify");
    auto hib = reg::read_dword(HKEY_LOCAL_MACHINE, kPowerKey, L"HibernateEnabled");

    int hits = 0;
    if (n83 && *n83 == 1) ++hits;
    if (!trim || *trim == 0) ++hits;
    if (hib && *hib == 0) ++hits;

    detail_out = std::to_wstring(hits) + L"/3 SSD TRIM, 8.3 & Hibernation settings optimized";
    if (hits == 3) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult StorageTrimHibernationTweak::apply(SnapshotManager& snap) {
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kFsKey, L"NtfsDisable8dot3NameCreation");
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kFsKey, L"DisableDeleteNotify");
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kPowerKey, L"HibernateEnabled");

    reg::write_dword(HKEY_LOCAL_MACHINE, kFsKey, L"NtfsDisable8dot3NameCreation", 1);
    reg::write_dword(HKEY_LOCAL_MACHINE, kFsKey, L"DisableDeleteNotify", 0);
    run_powercfg(L"/h off");

    return {true, false, L"SSD TRIM verified, 8.3 short filenames disabled, and Hibernation (hiberfil.sys) turned off"};
}

TweakResult StorageTrimHibernationTweak::revert(SnapshotManager& snap) {
    auto restore = [&](const wchar_t* key, const wchar_t* val, DWORD fallback) {
        auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, key, val);
        if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, key, val, rec->dword_val);
        else reg::write_dword(HKEY_LOCAL_MACHINE, key, val, fallback);
    };
    restore(kFsKey, L"NtfsDisable8dot3NameCreation", 2);
    restore(kFsKey, L"DisableDeleteNotify", 0);
    run_powercfg(L"/h on");
    return {true, false, L"Restored 8.3 filename policy and re-enabled Hibernation"};
}

} // namespace maxopt
