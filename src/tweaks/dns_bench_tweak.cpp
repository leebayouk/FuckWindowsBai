#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <icmpapi.h>

#include "tweaks/dns_bench_tweak.hpp"
#include "core/pure_logic.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

#include <vector>

namespace maxopt {

namespace {
constexpr wchar_t kDnsStateKey[] = L"SOFTWARE\\FuckWindowsBai";
constexpr wchar_t kDnsStateVal[] = L"AppliedDnsProvider";

int ping_ipv4_ms(const wchar_t* ip_str) {
    IN_ADDR addr{};
    if (InetPtonW(AF_INET, ip_str, &addr) != 1) return -1;

    struct UniqueIcmp {
        HANDLE h = INVALID_HANDLE_VALUE;
        ~UniqueIcmp() { if (h != INVALID_HANDLE_VALUE) IcmpCloseHandle(h); }
    } icmp_guard{IcmpCreateFile()};
    HANDLE icmp = icmp_guard.h;
    if (icmp == INVALID_HANDLE_VALUE) return -1;

    char send_data[32] = "FuckWindowsBaiDnsProbe";
    BYTE reply_buf[sizeof(ICMP_ECHO_REPLY) + 64]{};
    int best = -1;
    for (int i = 0; i < 2; ++i) {
        DWORD replies = IcmpSendEcho(icmp, addr.S_un.S_addr, send_data, sizeof(send_data),
                                     nullptr, reply_buf, sizeof(reply_buf), 1200);
        if (replies > 0) {
            auto* rep = reinterpret_cast<PICMP_ECHO_REPLY>(reply_buf);
            if (rep->Status == IP_SUCCESS) {
                int rtt = static_cast<int>(rep->RoundTripTime);
                if (best < 0 || rtt < best) best = rtt;
            }
        }
    }
    return best;
}

bool run_ps(const std::wstring& cmd) { return proc::run_hidden_ps(cmd, 30000); }
} // namespace

TweakState DnsBenchmarkTweak::inspect(std::wstring& detail_out) {
    auto saved = reg::read_string(HKEY_LOCAL_MACHINE, kDnsStateKey, kDnsStateVal);
    if (saved && !saved->empty()) {
        detail_out = L"Active gaming DNS: " + *saved;
        return TweakState::Applied;
    }
    detail_out = L"Default ISP/DHCP DNS (click Apply to benchmark 1.1.1.1 / 8.8.8.8 / 9.9.9.9)";
    return TweakState::Default;
}

TweakResult DnsBenchmarkTweak::apply(SnapshotManager&) {
    std::vector<logic::DnsCandidate> cands = {
        {L"Cloudflare", L"1.1.1.1", L"1.0.0.1", -1},
        {L"Google",     L"8.8.8.8", L"8.8.4.4", -1},
        {L"Quad9",      L"9.9.9.9", L"149.112.112.112", -1}
    };

    std::wstring summary;
    for (auto& c : cands) {
        c.rtt_ms = ping_ipv4_ms(c.primary.c_str());
        if (!summary.empty()) summary += L", ";
        summary += c.name + L"=" + (c.rtt_ms >= 0 ? (std::to_wstring(c.rtt_ms) + L"ms") : L"timeout");
    }

    int best = logic::pick_fastest_dns_index(cands);
    if (best < 0) {
        return {false, false, L"DNS benchmark failed (all probes timed out: " + summary + L")"};
    }

    const auto& win = cands[static_cast<size_t>(best)];
    std::wstring ps =
        L"Get-NetAdapter | Where-Object { $_.Status -eq 'Up' } | ForEach-Object { "
        L"  Set-DnsClientServerAddress -InterfaceIndex $_.ifIndex -ServerAddresses ('" +
        win.primary + L"','" + win.secondary + L"') -ErrorAction SilentlyContinue "
        L"}";
    if (!run_ps(ps)) {
        return {false, false, L"Failed to apply DNS via Set-DnsClientServerAddress"};
    }

    std::wstring tag = win.name + L" (" + win.primary + L", " + std::to_wstring(win.rtt_ms) + L"ms)";
    reg::write_string(HKEY_LOCAL_MACHINE, kDnsStateKey, kDnsStateVal, tag);
    return {true, false, L"Set fastest DNS: " + tag + L" | Probes: " + summary};
}

TweakResult DnsBenchmarkTweak::revert(SnapshotManager&) {
    run_ps(
        L"Get-NetAdapter | Where-Object { $_.Status -eq 'Up' } | ForEach-Object { "
        L"  Set-DnsClientServerAddress -InterfaceIndex $_.ifIndex -ResetServerAddresses -ErrorAction SilentlyContinue "
        L"}");
    reg::delete_value(HKEY_LOCAL_MACHINE, kDnsStateKey, kDnsStateVal);
    return {true, false, L"Restored automatic DHCP/ISP DNS on active adapters"};
}

} // namespace maxopt
