#include "tweaks/appx_tweak.hpp"
#include "core/win_raii.hpp"

#include <string>

namespace maxopt {

namespace {
constexpr const wchar_t* kRemovableAppx[] = {
    L"Clipchamp.Clipchamp",
    L"Microsoft.BingNews",
    L"Microsoft.BingWeather",
    L"Microsoft.BingSearch",
    L"Microsoft.MicrosoftSolitaireCollection",
    L"Microsoft.WindowsFeedbackHub",
    L"Microsoft.Getstarted",
    L"Microsoft.People",
    L"Microsoft.549981C3F5F10",
    L"Microsoft.YourPhone",
    L"Microsoft.ZuneMusic",
    L"Microsoft.ZuneVideo",
    L"Microsoft.MicrosoftOfficeHub",
    L"Microsoft.Todos",
    L"Microsoft.PowerAutomateDesktop",
    L"Microsoft.QuickAssist",
    L"Microsoft.WindowsMaps",
    L"Microsoft.SkypeApp",
    L"Microsoft.MixedReality.Portal",
    L"MicrosoftCorporationII.MicrosoftFamily",
    L"MicrosoftTeams"
};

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

std::wstring build_appx_array_literal() {
    std::wstring arr = L"@(";
    for (size_t i = 0; i < sizeof(kRemovableAppx) / sizeof(kRemovableAppx[0]); ++i) {
        if (i > 0) arr += L",";
        arr += L"'";
        arr += kRemovableAppx[i];
        arr += L"'";
    }
    arr += L")";
    return arr;
}
} // namespace

TweakState SafeAppxDebloatTweak::inspect(std::wstring& detail_out) {
    std::wstring cmd = L"$list=" + build_appx_array_literal() +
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
        detail_out = L"0 target inbox bloat packages installed";
        return TweakState::Applied;
    }
    detail_out = std::to_wstring(count) + L" consumer bloat AppX package(s) present";
    return TweakState::Default;
}

TweakResult SafeAppxDebloatTweak::apply(SnapshotManager&) {
    std::wstring cmd =
        L"$list=" + build_appx_array_literal() + L"; "
        L"foreach ($n in $list) { "
        L"  Get-AppxPackage -Name $n -AllUsers -ErrorAction SilentlyContinue | Remove-AppxPackage -AllUsers -ErrorAction SilentlyContinue; "
        L"  Get-AppxProvisionedPackage -Online | Where-Object { $_.DisplayName -eq $n } | Remove-AppxProvisionedPackage -Online -ErrorAction SilentlyContinue | Out-Null; "
        L"}";

    std::string out;
    DWORD code = 1;
    if (!run_powershell_capture(cmd, out, code)) {
        return {false, false, L"Failed to launch PowerShell for AppX removal"};
    }
    return {code == 0, false, L"Removed and deprovisioned safe-listed consumer AppX packages"};
}

TweakResult SafeAppxDebloatTweak::revert(SnapshotManager&) {
    return {true, false, L"Removed consumer AppX apps can be reinstalled individually from Microsoft Store"};
}

} // namespace maxopt
