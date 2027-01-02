#include "tweaks/dns_rsc_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"
#include "core/live_inspector.hpp"

#include <vector>

namespace maxopt {

namespace {
std::vector<std::wstring> active_adapter_guids() { return query_active_physical_adapter_guids(); }

bool run_ps(const std::wstring& cmd) { return proc::run_hidden_ps(cmd, 30000); }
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
