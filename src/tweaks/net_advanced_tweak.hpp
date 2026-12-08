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
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Standard Windows NetAdapter and TCP stack parameters. Fully reversible.";
    }
    Category category() const override { return Category::Network; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
