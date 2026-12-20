#include "tweaks/net_reset_tweak.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
bool run_hidden_exe(const wchar_t* cmdline) { return proc::run_hidden(cmdline ? cmdline : L"", 20000); }
} // namespace

TweakState NetworkStackResetTweak::inspect(std::wstring& detail_out) {
    detail_out = L"On-demand DNS/ARP flush + Winsock & TCP/IP stack reset";
    return TweakState::Default;
}

TweakResult NetworkStackResetTweak::apply(SnapshotManager&) {
    int ok = 0;
    if (run_hidden_exe(L"ipconfig.exe /flushdns")) ++ok;
    if (run_hidden_exe(L"arp.exe -d *")) ++ok;
    if (run_hidden_exe(L"netsh.exe winsock reset")) ++ok;
    if (run_hidden_exe(L"netsh.exe int ip reset")) ++ok;
    return {ok > 0, true, L"Flushed DNS/ARP and reset Winsock & TCP/IP (" + std::to_wstring(ok) + L"/4 commands OK; reboot recommended)"};
}

TweakResult NetworkStackResetTweak::revert(SnapshotManager&) {
    return {true, false, L"Network reset is a one-shot maintenance action; no revert needed"};
}

} // namespace maxopt
