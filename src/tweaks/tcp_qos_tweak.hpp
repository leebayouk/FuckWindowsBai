#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class TcpQosTweak : public ITweak {
public:
    std::wstring id() const override { return L"tcp_qos"; }
    std::wstring name() const override { return L"TCP/IP Stack & QoS Bandwidth Reserve Removal"; }
    std::wstring description() const override {
        return L"Removes Windows 20% QoS bandwidth reservation (NonBestEffortLimit=0) and tunes ephemeral ports and TIME_WAIT recycling.";
    }
    std::wstring what_it_does() const override {
        return L"Sets Psched\\NonBestEffortLimit=0 (unlocks full bandwidth when QoS apps run), DefaultTTL=64, MaxUserPort=65534, and TcpTimedWaitDelay=30 under Tcpip\\Parameters for faster socket recycling.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot. Removes Windows 20% QoS packet scheduler bandwidth cap (NonBestEffortLimit=0), sets DefaultTTL=64, expands ephemeral ports to 65534, and shortens TIME_WAIT socket recycling to 30 seconds.";
    }
    std::wstring on_disable_info() const override {
        return L"Deletes or restores NonBestEffortLimit, DefaultTTL, MaxUserPort, and TcpTimedWaitDelay from your snapshot. Reboot to return to stock TCP/QoS behavior.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Standard Windows TCP/IP and QoS Group Policy settings. Does not touch Windows Firewall or DNS. Reboot required; fully reversible.";
    }
    Category category() const override { return Category::Network; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
