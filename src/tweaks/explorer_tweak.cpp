#include "tweaks/explorer_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
constexpr wchar_t kClsidRoot[]   = L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}";
constexpr wchar_t kClsidInproc[] = L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}\\InprocServer32";
constexpr wchar_t kDesktopKey[]  = L"Control Panel\\Desktop";
constexpr wchar_t kMouseKey[]    = L"Control Panel\\Mouse";
constexpr wchar_t kAdvKey[]      = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced";
constexpr wchar_t kBagsKey[]     = L"Software\\Classes\\Local Settings\\Software\\Microsoft\\Windows\\Shell\\Bags\\AllFolders\\Shell";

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
    if (auto delay = reg::read_string(HKEY_CURRENT_USER, kDesktopKey, L"MenuShowDelay"); delay && *delay == L"0") ++hits;
    if (auto sync = reg::read_dword(HKEY_CURRENT_USER, kAdvKey, L"ShowSyncProviderNotifications"); sync && *sync == 0) ++hits;
    if (auto ft = reg::read_string(HKEY_CURRENT_USER, kBagsKey, L"FolderType"); ft && *ft == L"NotSpecified") ++hits;
    if (auto mh = reg::read_string(HKEY_CURRENT_USER, kMouseKey, L"MouseHoverTime"); mh && *mh == L"10") ++hits;

    detail_out = std::to_wstring(hits) + L"/5 Explorer & desktop snappiness tweaks active";
    if (hits == 5) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult ExplorerSnappinessTweak::apply(SnapshotManager& snap) {
    snap.record_reg_string(HKEY_CURRENT_USER, kDesktopKey, L"MenuShowDelay");
    snap.record_reg_string(HKEY_CURRENT_USER, kMouseKey, L"MouseHoverTime");
    snap.record_reg_string(HKEY_CURRENT_USER, kBagsKey, L"FolderType");
    snap.record_reg_dword(HKEY_CURRENT_USER, kAdvKey, L"ShowSyncProviderNotifications");
    snap.record_reg_dword(HKEY_CURRENT_USER, kAdvKey, L"Start_TrackProgs");
    snap.record_reg_dword(HKEY_CURRENT_USER, kAdvKey, L"Start_TrackDocs");
    snap.record_reg_dword(HKEY_CURRENT_USER, kAdvKey, L"ExtendedUIHoverTime");

    reg::write_string(HKEY_CURRENT_USER, kClsidInproc, L"", L"");
    reg::write_string(HKEY_CURRENT_USER, kDesktopKey, L"MenuShowDelay", L"0");
    reg::write_string(HKEY_CURRENT_USER, kMouseKey, L"MouseHoverTime", L"10");
    reg::write_string(HKEY_CURRENT_USER, kBagsKey, L"FolderType", L"NotSpecified");
    reg::write_dword(HKEY_CURRENT_USER, kAdvKey, L"ShowSyncProviderNotifications", 0);
    reg::write_dword(HKEY_CURRENT_USER, kAdvKey, L"Start_TrackProgs", 0);
    reg::write_dword(HKEY_CURRENT_USER, kAdvKey, L"Start_TrackDocs", 0);
    reg::write_dword(HKEY_CURRENT_USER, kAdvKey, L"ExtendedUIHoverTime", 100);

    DWORD_PTR res = 0;
    SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, reinterpret_cast<LPARAM>(L"Environment"),
                        SMTO_ABORTIFHUNG, 500, &res);

    return {true, false, L"Classic context menu, instant folder opening (FolderType=NotSpecified), MenuShowDelay=0 & MouseHoverTime=10 applied"};
}

TweakResult ExplorerSnappinessTweak::revert(SnapshotManager& snap) {
    RegDeleteTreeW(HKEY_CURRENT_USER, kClsidRoot);

    auto restore_str = [&](const wchar_t* key, const wchar_t* val, const wchar_t* fb, bool del_if_missing) {
        if (auto rec = snap.find_reg(HKEY_CURRENT_USER, key, val); rec && rec->existed) {
            reg::write_string(HKEY_CURRENT_USER, key, val, rec->str_val);
        } else if (del_if_missing) {
            reg::delete_value(HKEY_CURRENT_USER, key, val);
        } else {
            reg::write_string(HKEY_CURRENT_USER, key, val, fb);
        }
    };
    restore_str(kDesktopKey, L"MenuShowDelay", L"400", false);
    restore_str(kMouseKey, L"MouseHoverTime", L"400", false);
    restore_str(kBagsKey, L"FolderType", L"", true);

    for (const wchar_t* v : {L"ShowSyncProviderNotifications", L"Start_TrackProgs", L"Start_TrackDocs"}) {
        auto rec = snap.find_reg(HKEY_CURRENT_USER, kAdvKey, v);
        if (rec && rec->existed) reg::write_dword(HKEY_CURRENT_USER, kAdvKey, v, rec->dword_val);
        else reg::write_dword(HKEY_CURRENT_USER, kAdvKey, v, 1);
    }
    if (auto rec = snap.find_reg(HKEY_CURRENT_USER, kAdvKey, L"ExtendedUIHoverTime"); rec && rec->existed) {
        reg::write_dword(HKEY_CURRENT_USER, kAdvKey, L"ExtendedUIHoverTime", rec->dword_val);
    } else {
        reg::delete_value(HKEY_CURRENT_USER, kAdvKey, L"ExtendedUIHoverTime");
    }

    DWORD_PTR res = 0;
    SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, reinterpret_cast<LPARAM>(L"Environment"),
                        SMTO_ABORTIFHUNG, 500, &res);

    return {true, false, L"Restored default Windows Explorer, folder auto-discovery, and hover timings"};
}

} // namespace maxopt
