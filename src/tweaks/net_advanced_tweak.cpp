#include "tweaks/net_advanced_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
constexpr wchar_t kTcpKey[] = L"SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters";

bool run_cmd(const std::wstring& cmdline) {
    std::wstring cmd = cmdline;
    STARTUPINFOW si{sizeof(si)};
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    UniqueHandle hp(pi.hProcess), ht(pi.hThread);
    if (WaitForSingleObject(hp.h, 25000) != WAIT_OBJECT_0) return false;
    DWORD code = 1;
    GetExitCodeProcess(hp.h, &code);
    return code == 0;
}
} // namespace

TweakState NetworkRssTuningTweak::inspect(std::wstring& detail_out) {
    auto retx = reg::read_dword(HKEY_LOCAL_MACHINE, kTcpKey, L"TcpMaxDataRetransmissions");
    if (retx && *retx == 5) {
        detail_out = L"RSS multi-core scaling & fast TCP retransmit (5) active";
        return TweakState::Applied;
    }
    detail_out = L"Default Windows TCP/RSS profile";
    return TweakState::Default;
}

TweakResult NetworkRssTuningTweak::apply(SnapshotManager& snap) {
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kTcpKey, L"TcpMaxDataRetransmissions");
    reg::write_dword(HKEY_LOCAL_MACHINE, kTcpKey, L"TcpMaxDataRetransmissions", 5);

    run_cmd(L"netsh.exe int tcp set global rss=enabled ecncapability=disabled timestamps=disabled");
    run_cmd(L"netsh.exe int tcp set heuristics disabled");
    run_cmd(L"powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -Command "
            L"\"Get-NetAdapter | Where-Object { $_.Status -eq 'Up' } | Enable-NetAdapterRss -NoRestart -ErrorAction SilentlyContinue\"");

    return {true, false, L"Enabled multi-core RSS, disabled ECN/heuristics, set TcpMaxDataRetransmissions=5"};
}

TweakResult NetworkRssTuningTweak::revert(SnapshotManager& snap) {
    if (auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, kTcpKey, L"TcpMaxDataRetransmissions"); rec && rec->existed) {
        reg::write_dword(HKEY_LOCAL_MACHINE, kTcpKey, L"TcpMaxDataRetransmissions", rec->dword_val);
    } else {
        reg::delete_value(HKEY_LOCAL_MACHINE, kTcpKey, L"TcpMaxDataRetransmissions");
    }
    run_cmd(L"netsh.exe int tcp set global rss=enabled ecncapability=default timestamps=default");
    run_cmd(L"netsh.exe int tcp set heuristics default");
    return {true, false, L"Restored default Windows TCP/RSS parameters"};
}

} // namespace maxopt
