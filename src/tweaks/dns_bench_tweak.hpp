#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class DnsBenchmarkTweak : public ITweak {
public:
    std::wstring id() const override { return L"dns_benchmark_switch"; }
    std::wstring name() const override { return L"DNS Benchmark & One-Click Fastest Gaming DNS"; }
    std::wstring description() const override {
        return L"Pings Cloudflare (1.1.1.1), Google (8.8.8.8), and Quad9 (9.9.9.9) via ICMP and applies the lowest-latency DNS to active adapters.";
    }
    std::wstring what_it_does() const override {
        return L"Sends live ICMP echo probes (IcmpSendEcho) to Cloudflare (1.1.1.1 / 1.0.0.1), Google (8.8.8.8 / 8.8.4.4), and Quad9 (9.9.9.9 / 149.112.112.112), selects the provider with the lowest round-trip time from your network, and applies it to active Ethernet/Wi-Fi adapters via Set-DnsClientServerAddress.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect immediately (no reboot needed). Sends live ICMP ping probes to Cloudflare (1.1.1.1), Google (8.8.8.8), and Quad9 (9.9.9.9), logs exact millisecond results, and switches active Ethernet/Wi-Fi adapters to the fastest responding provider.";
    }
    std::wstring on_disable_info() const override {
        return L"Resets IPv4 DNS on all active adapters back to automatic DHCP / ISP DNS immediately.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Uses standard Windows IPv4 DNS settings. Clicking Revert restores automatic DHCP/ISP DNS immediately.";
    }
    Category category() const override { return Category::Network; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
