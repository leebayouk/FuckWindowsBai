#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class NetworkRssTuningTweak : public ITweak {
public:
    std::wstring id() const override { return L"net_rss_multicore"; }
    std::wstring name() const override { return L"Multi-Core Network RSS & TCP Retransmit Tuning"; }
    std::wstring description() const override {
        return L"Enables Receive Side Scaling (RSS) across CPU cores, disables Nagle/ECN bloat, and sets fast TCP retransmission thresholds.";
    }
    std::wstring what_it_does() const override {
        return L"Enables multi-core Receive Side Scaling (Enable-NetAdapterRss) on active NICs so incoming packets spread across cores instead of bottlenecking Core 0, sets TCPMaxDataRetransmissions=5, and disables ECN/Heuristics via netsh int tcp.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect immediately. Enables multi-core Receive Side Scaling (RSS) across CPU cores, disables TCP ECN/timestamps/auto-tuning heuristics that can add jitter on some routers, and sets TcpMaxDataRetransmissions=5.";
    }
    std::wstring on_disable_info() const override {
        return L"Resets netsh TCP global ECN/timestamps/heuristics back to Windows defaults and restores TcpMaxDataRetransmissions from your snapshot.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Standard Windows NetAdapter and TCP stack parameters. Fully reversible.";
    }
    Category category() const override { return Category::Network; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
