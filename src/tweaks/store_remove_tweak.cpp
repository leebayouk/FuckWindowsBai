#include "tweaks/store_remove_tweak.hpp"
#include "core/pure_logic.hpp"
#include "core/service_util.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

#include <string>

namespace maxopt {

namespace {
constexpr const wchar_t* kStoreAppx[] = {
    L"Microsoft.WindowsStore",
    L"Microsoft.StorePurchaseApp",
    L"Microsoft.GamingServices",
    L"Microsoft.GamingApp",
    L"Microsoft.XboxIdentityProvider",
    L"Microsoft.Xbox.TCUI"
};

constexpr const wchar_t* kStoreServices[] = {
    L"GamingServices",
    L"GamingServicesNet",
    L"InstallService"
};

bool run_ps_capture(const std::wstring& ps_cmd, std::string& stdout_out, DWORD& exit_code) {
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE rpipe = nullptr, wpipe = nullptr;
    if (!CreatePipe(&rpipe, &wpipe, &sa, 0)) return false;
    UniqueHandle hread(rpipe), hwrite(wpipe);
    SetHandleInformation(hread.h, HANDLE_FLAG_INHERIT, 0);

    std::wstring cmdline = L"powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -Command \"" + ps_cmd + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hwrite.h;
    si.hStdError = hwrite.h;

    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmdline.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    UniqueHandle hproc(pi.hProcess), hthread(pi.hThread);
    hwrite.reset();

    char buf[512];
    DWORD read = 0;
    stdout_out.clear();
    while (ReadFile(hread.h, buf, sizeof(buf), &read, nullptr) && read > 0) {
        stdout_out.append(buf, read);
    }

    if (WaitForSingleObject(hproc.h, 90000) != WAIT_OBJECT_0) return false;
    GetExitCodeProcess(hproc.h, &exit_code);
    return true;
}

std::wstring build_store_array() {
    std::wstring arr = L"@(";
    for (size_t i = 0; i < sizeof(kStoreAppx) / sizeof(kStoreAppx[0]); ++i) {
        if (i > 0) arr += L",";
        arr += L"'";
        arr += kStoreAppx[i];
        arr += L"'";
    }
    arr += L")";
    return arr;
}
} // namespace

TweakState StoreGamingRemoveTweak::inspect(std::wstring& detail_out) {
    constexpr wchar_t kPkgRepo[] =
        L"Software\\Classes\\Local Settings\\Software\\Microsoft\\Windows\\CurrentVersion\\AppModel\\Repository\\Packages";
    HKEY raw = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kPkgRepo, 0, KEY_ENUMERATE_SUB_KEYS, &raw) == ERROR_SUCCESS) {
        UniqueHKey key(raw);
        constexpr size_t kTotal = sizeof(kStoreAppx) / sizeof(kStoreAppx[0]);
        bool matched[kTotal]{};
        size_t hits = 0;
        wchar_t sub[256]{};
        for (DWORD i = 0; ; ++i) {
            DWORD len = 256;
            if (RegEnumKeyExW(key.k, i, sub, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
            std::wstring_view full(sub, len);
            for (size_t p = 0; p < kTotal; ++p) {
                if (matched[p]) continue;
                if (logic::appx_full_name_matches_package(full, kStoreAppx[p])) {
                    matched[p] = true;
                    ++hits;
                }
            }
        }
        if (hits == 0) {
            detail_out = L"Microsoft Store & Gaming Services removed";
            return TweakState::Applied;
        }
        detail_out = std::to_wstring(hits) + L" Store/Gaming package(s) installed";
        return TweakState::Default;
    }

    std::wstring cmd = L"$list=" + build_store_array() +
                       L"; @(Get-AppxPackage | Where-Object { $list -contains $_.Name }).Count";
    std::string out;
    DWORD code = 1;
    if (!run_ps_capture(cmd, out, code) || code != 0) {
        detail_out = L"Could not query Store & Gaming Services packages";
        return TweakState::Error;
    }
    auto count = logic::parse_nonneg_int(out);
    if (!count.has_value()) {
        detail_out = L"Unexpected AppX query output";
        return TweakState::Error;
    }

    if (*count == 0) {
        detail_out = L"Microsoft Store & Gaming Services removed";
        return TweakState::Applied;
    }
    detail_out = std::to_wstring(*count) + L" Store/Gaming package(s) installed";
    return TweakState::Default;
}

TweakResult StoreGamingRemoveTweak::apply(SnapshotManager& snap) {
    size_t svcs_disabled = 0;
    for (const wchar_t* s : kStoreServices) {
        std::wstring key = std::wstring(L"SYSTEM\\CurrentControlSet\\Services\\") + s;
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, key.c_str(), L"Start");
        if (service_util::set_service_start_type(s, SERVICE_DISABLED, true).ok) ++svcs_disabled;
    }

    std::wstring cmd =
        L"$list=" + build_store_array() + L"; "
        L"Get-AppxPackage | Where-Object { $list -contains $_.Name } | "
        L"  Remove-AppxPackage -ErrorAction SilentlyContinue";

    std::string out;
    DWORD code = 1;
    if (!run_ps_capture(cmd, out, code)) {
        return {false, false, L"Failed to launch PowerShell for Store/Gaming Services removal"};
    }
    return {code == 0, true, L"Removed Microsoft Store & Gaming Services (" + std::to_wstring(svcs_disabled) +
                             L" service(s) disabled; reboot recommended)"};
}

TweakResult StoreGamingRemoveTweak::revert(SnapshotManager& snap) {
    for (const wchar_t* s : kStoreServices) {
        std::wstring key = std::wstring(L"SYSTEM\\CurrentControlSet\\Services\\") + s;
        DWORD target = SERVICE_DEMAND_START;
        if (auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, key.c_str(), L"Start"); rec && rec->existed) {
            target = rec->dword_val;
        }
        service_util::set_service_start_type(s, target, false);
    }

    std::string out;
    DWORD code = 1;
    run_ps_capture(L"Start-Service InstallService -ErrorAction SilentlyContinue; Start-Process wsreset.exe -ArgumentList '-i' -ErrorAction SilentlyContinue", out, code);
    return {true, true, L"Re-enabled Store/Gaming services and triggered Microsoft Store reinstall (wsreset -i)"};
}

} // namespace maxopt
