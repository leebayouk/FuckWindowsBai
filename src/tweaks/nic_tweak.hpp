#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class NicLatencyTweak : public ITweak {
public:
    std::wstring id() const override { return L"nic_latency"; }
    std::wstring name() const override { return L"Active NIC Low-Latency Tuning (TCPNoDelay, EEE Off)"; }
    std::wstring description() const override {
        return L"Sets TcpAckFrequency=1 and TCPNoDelay=1 on active adapters, and disables EEE, Interrupt Moderation, and Power Saving where supported.";
    }
    std::wstring what_it_does() const override {
        return L"Detects active up Ethernet/Wi-Fi adapters via GetAdaptersAddresses, disables Nagle packet coalescing (TcpAckFrequency = 1, TCPNoDelay = 1), and turns off driver power-saving/batching flags (*EEE, *InterruptModeration, *FlowControl, PowerSavingMode, EnableGreenEthernet) if present on your NIC driver.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Does not modify Windows Firewall, DNS, or routing tables. Slightly higher CPU usage under heavy downloads because interrupt batching is off; fully reversible.";
    }
    Category category() const override { return Category::Network; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
