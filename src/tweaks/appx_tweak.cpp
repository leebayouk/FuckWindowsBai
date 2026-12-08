#include "tweaks/appx_tweak.hpp"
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

    WaitForSingleObject(hproc.h, 60000);
    GetExitCodeProcess(hproc.h, &exit_code);
    return true;
}
} // namespace

SafeAppxDebloatTweak::SafeAppxDebloatTweak(
    std::wstring id, std::wstring name, std::wstring desc,
    std::wstring what, std::wstring safety,
    std::vector<std::wstring> packages, bool optional)
    : id_(std::move(id)), name_(std::move(name)), desc_(std::move(desc)),
      what_(std::move(what)), safety_(std::move(safety)),
      packages_(std::move(packages)), optional_(optional) {}

std::wstring SafeAppxDebloatTweak::build_array_literal() const {
    std::wstring arr = L"@(";
    for (size_t i = 0; i < packages_.size(); ++i) {
        if (i > 0) arr += L",";
        arr += L"'";
        arr += packages_[i];
        arr += L"'";
    }
    arr += L")";
    return arr;
}

TweakState SafeAppxDebloatTweak::inspect(std::wstring& detail_out) {
    std::wstring cmd = L"$list=" + build_array_literal() +
                       L"; (Get-AppxPackage | Where-Object { $list -contains $_.Name }).Count";
    std::string out;
    DWORD code = 1;
    if (!run_powershell_capture(cmd, out, code) || code != 0) {
        detail_out = L"Could not query AppX packages";
        return TweakState::Default;
    }
    int count = 0;
    try { count = std::stoi(out); } catch (...) { count = 0; }

    if (count == 0) {
        detail_out = L"0 target bloat packages installed";
        return TweakState::Applied;
    }
    detail_out = std::to_wstring(count) + L" bloat AppX package(s) currently installed";
    return TweakState::Default;
}

TweakResult SafeAppxDebloatTweak::apply(SnapshotManager&) {
    std::wstring cmd =
        L"$list=" + build_array_literal() + L"; "
        L"foreach ($n in $list) { "
        L"  Get-AppxPackage -Name $n -AllUsers -ErrorAction SilentlyContinue | Remove-AppxPackage -AllUsers -ErrorAction SilentlyContinue; "
        L"  Get-AppxProvisionedPackage -Online | Where-Object { $_.DisplayName -eq $n } | Remove-AppxProvisionedPackage -Online -ErrorAction SilentlyContinue | Out-Null; "
        L"}";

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
