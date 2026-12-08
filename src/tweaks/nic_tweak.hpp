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
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot. Disables Nagle's algorithm (TcpAckFrequency=1, TCPNoDelay=1) so small game packets transmit immediately instead of waiting to batch, and disables NIC Energy-Efficient Ethernet (EEE), Interrupt Moderation, Flow Control, and Power Saving where supported. Expect lower ping jitter; slight CPU bump during full-speed downloads.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores TcpAckFrequency, TCPNoDelay, and all original NIC driver power/moderation registry strings from your snapshot. Reboot to re-enable NIC power saving.";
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
