#include "tweaks/bcd_tweak.hpp"
#include "core/pure_logic.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
bool run_bcdedit(const wchar_t* args, std::string& out, DWORD& code) {
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE rpipe = nullptr, wpipe = nullptr;
    if (!CreatePipe(&rpipe, &wpipe, &sa, 0)) return false;
    UniqueHandle hread(rpipe), hwrite(wpipe);
    SetHandleInformation(hread.h, HANDLE_FLAG_INHERIT, 0);

    std::wstring cmd = std::wstring(L"bcdedit.exe ") + args;
    STARTUPINFOW si{sizeof(si)};
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hwrite.h;
    si.hStdError = hwrite.h;

    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    UniqueHandle hp(pi.hProcess), ht(pi.hThread);
    hwrite.reset();

    char buf[512];
    DWORD read = 0;
    out.clear();
    while (ReadFile(hread.h, buf, sizeof(buf), &read, nullptr) && read > 0) {
        out.append(buf, read);
    }
    if (WaitForSingleObject(hp.h, 15000) != WAIT_OBJECT_0) return false;
    GetExitCodeProcess(hp.h, &code);
    return true;
}
} // namespace

TweakState BcdTimerTweak::inspect(std::wstring& detail_out) {
    std::string out;
    DWORD code = 1;
    if (!run_bcdedit(L"/enum {current}", out, code) || code != 0) {
        detail_out = L"Could not query BCD store";
        return TweakState::Default;
    }
    if (logic::parse_bcd_disabledynamictick_yes(out)) {
        detail_out = L"disabledynamictick = Yes (steady kernel timer)";
        return TweakState::Applied;
    }
    detail_out = L"Default Windows dynamic tick active";
    return TweakState::Default;
}

TweakResult BcdTimerTweak::apply(SnapshotManager&) {
    std::string out;
    DWORD code = 1;
    if (!run_bcdedit(L"/set disabledynamictick yes", out, code) || code != 0) {
        return {false, false, L"bcdedit /set disabledynamictick yes failed"};
    }
    return {true, true, L"Set BCD disabledynamictick = Yes (reboot required)"};
}

TweakResult BcdTimerTweak::revert(SnapshotManager&) {
    std::string out;
    DWORD code = 1;
    run_bcdedit(L"/deletevalue disabledynamictick", out, code);
    return {true, true, L"Restored default Windows BCD dynamic tick (reboot required)"};
}

} // namespace maxopt
