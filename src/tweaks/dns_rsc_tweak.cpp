#include <winsock2.h>
#include <iphlpapi.h>

#include "tweaks/dns_rsc_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

#include <vector>

namespace maxopt {

namespace {
std::vector<std::wstring> active_adapter_guids() {
    std::vector<std::wstring> guids;
    ULONG sz = 16384;
    std::vector<BYTE> buf(sz);
    ULONG rc = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST, nullptr,
                                    reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data()), &sz);
    if (rc == ERROR_BUFFER_OVERFLOW) {
        buf.resize(sz);
        rc = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST, nullptr,
                                  reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data()), &sz);
    }
    if (rc != ERROR_SUCCESS) return guids;

    for (auto* cur = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data()); cur; cur = cur->Next) {
        if (cur->OperStatus != IfOperStatusUp) continue;
        if (cur->IfType != IF_TYPE_ETHERNET_CSMACD && cur->IfType != IF_TYPE_IEEE80211) continue;
        if (!cur->AdapterName) continue;
        int wlen = MultiByteToWideChar(CP_UTF8, 0, cur->AdapterName, -1, nullptr, 0);
        if (wlen > 1) {
            std::wstring g(static_cast<size_t>(wlen), L'\0');
            MultiByteToWideChar(CP_UTF8, 0, cur->AdapterName, -1, g.data(), wlen);
            if (!g.empty() && g.back() == L'\0') g.pop_back();
            guids.push_back(std::move(g));
        }
    }
    return guids;
}

bool run_ps(const std::wstring& cmd) {
    std::wstring full = L"powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -Command \"" + cmd + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, full.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    UniqueHandle hp(pi.hProcess), ht(pi.hThread);
    if (WaitForSingleObject(hp.h, 30000) != WAIT_OBJECT_0) return false;
    DWORD code = 1;
    GetExitCodeProcess(hp.h, &code);
    return code == 0;
}
} // namespace

TweakState NetworkRscLsoTweak::inspect(std::wstring& detail_out) {
    auto guids = active_adapter_guids();
    if (guids.empty()) {
        detail_out = L"No active Ethernet/Wi-Fi adapter detected";
        return TweakState::Default;
    }
    size_t netbios_off = 0;
    for (const auto& g : guids) {
        std::wstring k = L"SYSTEM\\CurrentControlSet\\Services\\NetBT\\Parameters\\Interfaces\\Tcpip_" + g;
        auto v = reg::read_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"NetbiosOptions");
        if (v && *v == 2) ++netbios_off;
    }
    detail_out = std::to_wstring(netbios_off) + L"/" + std::to_wstring(guids.size()) + L" active NIC(s) NetBIOS/RSC tuned";
    if (netbios_off == guids.size()) return TweakState::Applied;
    if (netbios_off > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult NetworkRscLsoTweak::apply(SnapshotManager& snap) {
    auto guids = active_adapter_guids();
    for (const auto& g : guids) {
        std::wstring k = L"SYSTEM\\CurrentControlSet\\Services\\NetBT\\Parameters\\Interfaces\\Tcpip_" + g;
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"NetbiosOptions");
        reg::write_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"NetbiosOptions", 2);
    }
    run_ps(
        L"Get-NetAdapter | Where-Object { $_.Status -eq 'Up' } | ForEach-Object { "
        L"  Disable-NetAdapterRsc -Name $_.Name -IPv4 -IPv6 -NoRestart -ErrorAction SilentlyContinue; "
        L"  Disable-NetAdapterLso -Name $_.Name -IPv4 -IPv6 -NoRestart -ErrorAction SilentlyContinue "
        L"}");
    return {true, false, L"Disabled NetBIOS over TCP/IP, RSC, and LSO on active adapter(s)"};
}

TweakResult NetworkRscLsoTweak::revert(SnapshotManager& snap) {
    auto guids = active_adapter_guids();
    for (const auto& g : guids) {
        std::wstring k = L"SYSTEM\\CurrentControlSet\\Services\\NetBT\\Parameters\\Interfaces\\Tcpip_" + g;
        auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, k.c_str(), L"NetbiosOptions");
        if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"NetbiosOptions", rec->dword_val);
        else reg::write_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"NetbiosOptions", 0);
    }
    run_ps(
        L"Get-NetAdapter | Where-Object { $_.Status -eq 'Up' } | ForEach-Object { "
        L"  Enable-NetAdapterRsc -Name $_.Name -IPv4 -IPv6 -NoRestart -ErrorAction SilentlyContinue; "
        L"  Enable-NetAdapterLso -Name $_.Name -IPv4 -IPv6 -NoRestart -ErrorAction SilentlyContinue "
        L"}");
    return {true, false, L"Re-enabled NetBIOS, RSC, and LSO defaults"};
}

} // namespace maxopt
