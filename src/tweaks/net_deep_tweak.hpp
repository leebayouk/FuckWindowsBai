#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class NetworkDeepStackTweak : public ITweak {
public:
    std::wstring id() const override { return L"net_ndu_afd_udp"; }
    std::wstring name() const override { return L"Disable NDU Driver Leak & AFD Fast UDP Gaming Path"; }
    std::wstring description() const override {
        return L"Disables the NDU monitoring driver (fixes non-paged pool leaks/DPC spikes) and tunes AFD FastSendDatagramThreshold=1500 for UDP games.";
    }
    std::wstring what_it_does() const override {
        return L"Sets Services\\Ndu\\Start=4 (stops Network Data Usage driver RAM leaks), tunes AFD\\Parameters (FastSendDatagramThreshold=1500, FastCopyReceiveThreshold=1500, DoNotHoldNicBuffers=1) for 128-tick UDP game packets, disables LanmanWorkstation bandwidth throttling, and disables ICMP redirects.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect after reboot. Disables the NDU (Network Data Usage) kernel driver which is known to cause non-paged pool RAM leaks and network DPC spikes, tunes AFD fast-path thresholds (1500 bytes) for UDP game packets, and disables SMB bandwidth throttling and ICMP redirects.";
    }
    std::wstring on_disable_info() const override {
        return L"Re-enables the Ndu driver (Start=2) and restores AFD, LanmanWorkstation, and ICMP redirect keys from your snapshot. Reboot to restore Task Manager per-app network history.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Never modifies Windows Firewall, DNS, or routing tables. Reboot required; fully reversible.";
    }
    Category category() const override { return Category::Network; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
