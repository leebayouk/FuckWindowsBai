#include "tweaks/appx_tweak.hpp"
#include "core/pure_logic.hpp"
#include "core/win_raii.hpp"

#include <string>

namespace maxopt {

namespace {
bool run_powershell_capture(const std::wstring& ps_cmd, std::string& stdout_out, DWORD& exit_code) {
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
} // namespace

SafeAppxDebloatTweak::SafeAppxDebloatTweak(
    std::wstring id, std::wstring name, std::wstring desc,
    std::wstring what, std::wstring on_enable, std::wstring on_disable, std::wstring safety,
    std::vector<std::wstring> packages, bool optional)
    : id_(std::move(id)), name_(std::move(name)), desc_(std::move(desc)),
      what_(std::move(what)), on_enable_(std::move(on_enable)), on_disable_(std::move(on_disable)),
      safety_(std::move(safety)), packages_(std::move(packages)), optional_(optional) {}

std::wstring SafeAppxDebloatTweak::build_array_literal() const {
    std::wstring arr = L"@(";
    bool first = true;
    for (const auto& pkg : packages_) {
        if (logic::is_protected_appx_package(pkg)) continue;
        if (!first) arr += L",";
        first = false;
        arr += L"'";
        arr += pkg;
        arr += L"'";
    }
    arr += L")";
    return arr;
}

TweakState SafeAppxDebloatTweak::inspect(std::wstring& detail_out) {
    // Fast native registry inspection (<1 ms) instead of spawning PowerShell on every refresh
    constexpr wchar_t kPkgRepo[] =
        L"Software\\Classes\\Local Settings\\Software\\Microsoft\\Windows\\CurrentVersion\\AppModel\\Repository\\Packages";
    HKEY raw = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kPkgRepo, 0, KEY_ENUMERATE_SUB_KEYS, &raw) == ERROR_SUCCESS) {
        UniqueHKey key(raw);
        size_t hits = 0;
        std::vector<bool> matched(packages_.size(), false);
        wchar_t sub[256]{};
        for (DWORD i = 0; ; ++i) {
            DWORD len = 256;
            if (RegEnumKeyExW(key.k, i, sub, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
            std::wstring_view full(sub, len);
            for (size_t p = 0; p < packages_.size(); ++p) {
                if (matched[p] || logic::is_protected_appx_package(packages_[p])) continue;
                if (logic::appx_full_name_matches_package(full, packages_[p])) {
                    matched[p] = true;
                    ++hits;
                }
            }
        }
        if (hits == 0) {
            detail_out = L"0 target bloat packages installed";
            return TweakState::Applied;
        }
        detail_out = std::to_wstring(hits) + L" bloat AppX package(s) currently installed";
        return TweakState::Default;
    }

    std::wstring cmd = L"$list=" + build_array_literal() +
                       L"; @(Get-AppxPackage | Where-Object { $list -contains $_.Name }).Count";
    std::string out;
    DWORD code = 1;
    if (!run_powershell_capture(cmd, out, code) || code != 0) {
        detail_out = L"Could not query AppX packages";
        return TweakState::Error;
    }
    auto count = logic::parse_nonneg_int(out);
    if (!count.has_value()) {
        detail_out = L"Unexpected AppX query output";
        return TweakState::Error;
    }

    if (*count == 0) {
        detail_out = L"0 target bloat packages installed";
        return TweakState::Applied;
    }
    detail_out = std::to_wstring(*count) + L" bloat AppX package(s) currently installed";
    return TweakState::Default;
}

TweakResult SafeAppxDebloatTweak::apply(SnapshotManager&) {
    std::wstring cmd =
        L"$list=" + build_array_literal() + L"; "
        L"Get-AppxPackage -AllUsers | Where-Object { $list -contains $_.Name } | "
        L"  Remove-AppxPackage -AllUsers -ErrorAction SilentlyContinue; "
        L"Get-AppxProvisionedPackage -Online | Where-Object { $list -contains $_.DisplayName } | "
        L"  Remove-AppxProvisionedPackage -Online -ErrorAction SilentlyContinue | Out-Null";

    std::string out;
    DWORD code = 1;
    if (!run_powershell_capture(cmd, out, code)) {
        return {false, false, L"Failed to launch PowerShell for AppX removal"};
    }
    return {code == 0, false, L"Removed and deprovisioned selected Microsoft AppX packages"};
}

TweakResult SafeAppxDebloatTweak::revert(SnapshotManager&) {
    return {true, false, L"Removed Microsoft AppX apps can be reinstalled anytime from Microsoft Store"};
}

} // namespace maxopt
