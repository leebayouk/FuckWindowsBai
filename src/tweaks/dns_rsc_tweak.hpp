#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class NetworkRscLsoTweak : public ITweak {
public:
    std::wstring id() const override { return L"net_rsc_lso"; }
    std::wstring name() const override { return L"Disable NIC RSC/LSO Coalescing & NetBIOS Overhead"; }
    std::wstring description() const override {
        return L"Disables Receive Segment Coalescing (RSC), Large Send Offload (LSO), and NetBIOS over TCP/IP on active adapters to cut packet jitter.";
    }
    std::wstring what_it_does() const override {
        return L"Runs Disable-NetAdapterRsc and Disable-NetAdapterLso on active Ethernet/Wi-Fi adapters (stopping the NIC from buffering/coalescing game packets) and sets NetbiosOptions=2 on active NetBT interfaces to eliminate legacy NetBIOS broadcast chatter.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect immediately on active Ethernet/Wi-Fi adapters. Turns off Receive Segment Coalescing (RSC) and Large Send Offload (LSO) so the NIC stops buffering game packets, and disables legacy NetBIOS over TCP/IP broadcast traffic.";
    }
    std::wstring on_disable_info() const override {
        return L"Re-enables RSC and LSO via PowerShell NetAdapter cmdlets and restores NetbiosOptions to your snapshot value (or default 0).";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Standard Windows PowerShell NetAdapter and NetBT parameters. Slightly higher CPU usage on gigabit file transfers; fully reversible.";
    }
    Category category() const override { return Category::Network; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
