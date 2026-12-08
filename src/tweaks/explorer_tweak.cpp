#include "tweaks/explorer_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
constexpr wchar_t kClsidRoot[]  = L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}";
constexpr wchar_t kClsidInproc[] = L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}\\InprocServer32";
constexpr wchar_t kDesktopKey[] = L"Control Panel\\Desktop";
constexpr wchar_t kAdvKey[]     = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced";

bool has_classic_context_menu() {
    HKEY raw = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kClsidInproc, 0, KEY_QUERY_VALUE, &raw) != ERROR_SUCCESS) return false;
    RegCloseKey(raw);
    return true;
}
} // namespace

TweakState ExplorerSnappinessTweak::inspect(std::wstring& detail_out) {
    int hits = 0;
    if (has_classic_context_menu()) ++hits;
    auto delay = reg::read_string(HKEY_CURRENT_USER, kDesktopKey, L"MenuShowDelay");
    if (delay && *delay == L"0") ++hits;
    auto sync = reg::read_dword(HKEY_CURRENT_USER, kAdvKey, L"ShowSyncProviderNotifications");
    if (sync && *sync == 0) ++hits;

    detail_out = std::to_wstring(hits) + L"/3 Explorer snappiness tweaks active";
    if (hits == 3) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult ExplorerSnappinessTweak::apply(SnapshotManager& snap) {
    snap.record_reg_string(HKEY_CURRENT_USER, kDesktopKey, L"MenuShowDelay");
    snap.record_reg_dword(HKEY_CURRENT_USER, kAdvKey, L"ShowSyncProviderNotifications");
    snap.record_reg_dword(HKEY_CURRENT_USER, kAdvKey, L"Start_TrackProgs");

    reg::write_string(HKEY_CURRENT_USER, kClsidInproc, L"", L"");
    reg::write_string(HKEY_CURRENT_USER, kDesktopKey, L"MenuShowDelay", L"0");
    reg::write_dword(HKEY_CURRENT_USER, kAdvKey, L"ShowSyncProviderNotifications", 0);
    reg::write_dword(HKEY_CURRENT_USER, kAdvKey, L"Start_TrackProgs", 0);

    return {true, false, L"Classic context menu enabled, MenuShowDelay=0, Explorer ads off (restart Explorer/sign out)"};
}

TweakResult ExplorerSnappinessTweak::revert(SnapshotManager& snap) {
    RegDeleteTreeW(HKEY_CURRENT_USER, kClsidRoot);

    if (auto rec = snap.find_reg(HKEY_CURRENT_USER, kDesktopKey, L"MenuShowDelay"); rec && rec->existed) {
        reg::write_string(HKEY_CURRENT_USER, kDesktopKey, L"MenuShowDelay", rec->str_val);
    } else {
        reg::write_string(HKEY_CURRENT_USER, kDesktopKey, L"MenuShowDelay", L"400");
    }

    for (const wchar_t* v : {L"ShowSyncProviderNotifications", L"Start_TrackProgs"}) {
        auto rec = snap.find_reg(HKEY_CURRENT_USER, kAdvKey, v);
        if (rec && rec->existed) reg::write_dword(HKEY_CURRENT_USER, kAdvKey, v, rec->dword_val);
        else reg::write_dword(HKEY_CURRENT_USER, kAdvKey, v, 1);
    }
    return {true, false, L"Restored default Windows 11 context menu and Explorer settings"};
}

} // namespace maxopt
