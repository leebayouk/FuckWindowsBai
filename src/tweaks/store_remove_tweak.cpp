#include "tweaks/store_remove_tweak.hpp"
#include "core/pure_logic.hpp"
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

    WaitForSingleObject(hproc.h, 90000);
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
    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT));
    for (const wchar_t* s : kStoreServices) {
        std::wstring key = std::wstring(L"SYSTEM\\CurrentControlSet\\Services\\") + s;
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, key.c_str(), L"Start");
        bool done = false;
        if (scm) {
            UniqueScHandle sh(OpenServiceW(scm.h, s, SERVICE_CHANGE_CONFIG | SERVICE_STOP));
            if (sh) {
                SERVICE_STATUS st{};
                ControlService(sh.h, SERVICE_CONTROL_STOP, &st);
                if (ChangeServiceConfigW(sh.h, SERVICE_NO_CHANGE, SERVICE_DISABLED, SERVICE_NO_CHANGE,
                                         nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr)) {
                    done = true;
                }
            }
        }
        if (!done && reg::write_dword(HKEY_LOCAL_MACHINE, key.c_str(), L"Start", 4) == ERROR_SUCCESS) {
            done = true;
        }
        if (done) ++svcs_disabled;
    }

    std::wstring cmd =
        L"$list=" + build_store_array() + L"; "
        L"Get-AppxPackage -AllUsers | Where-Object { $list -contains $_.Name } | "
        L"  Remove-AppxPackage -AllUsers -ErrorAction SilentlyContinue; "
        L"Get-AppxProvisionedPackage -Online | Where-Object { $list -contains $_.DisplayName } | "
        L"  Remove-AppxProvisionedPackage -Online -ErrorAction SilentlyContinue | Out-Null";

    std::string out;
    DWORD code = 1;
    if (!run_ps_capture(cmd, out, code)) {
        return {false, false, L"Failed to launch PowerShell for Store/Gaming Services removal"};
    }
    return {code == 0, true, L"Removed Microsoft Store & Gaming Services (" + std::to_wstring(svcs_disabled) +
                             L" service(s) disabled; reboot recommended)"};
}

TweakResult StoreGamingRemoveTweak::revert(SnapshotManager& snap) {
    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT));
    for (const wchar_t* s : kStoreServices) {
        std::wstring key = std::wstring(L"SYSTEM\\CurrentControlSet\\Services\\") + s;
        DWORD target = SERVICE_DEMAND_START;
        if (auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, key.c_str(), L"Start"); rec && rec->existed) {
            target = rec->dword_val;
        }
        if (scm) {
            UniqueScHandle sh(OpenServiceW(scm.h, s, SERVICE_CHANGE_CONFIG));
            if (sh) {
                ChangeServiceConfigW(sh.h, SERVICE_NO_CHANGE, target, SERVICE_NO_CHANGE,
                                     nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
            }
        }
        reg::write_dword(HKEY_LOCAL_MACHINE, key.c_str(), L"Start", target);
    }

    std::string out;
    DWORD code = 1;
    run_ps_capture(L"Start-Process wsreset.exe -ArgumentList '-i' -ErrorAction SilentlyContinue", out, code);
    return {true, true, L"Re-enabled Store/Gaming services and triggered Microsoft Store reinstall (wsreset -i)"};
}

} // namespace maxopt
