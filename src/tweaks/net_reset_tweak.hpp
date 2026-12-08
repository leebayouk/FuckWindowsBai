#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class NetworkStackResetTweak : public ITweak {
public:
    std::wstring id() const override { return L"net_stack_reset"; }
    std::wstring name() const override { return L"One-Click Network Stack Reset & DNS/ARP Flush"; }
    std::wstring description() const override {
        return L"Flushes DNS resolver cache, clears ARP table, and resets Winsock and TCP/IP stack to fix routing or packet-loss issues.";
    }
    std::wstring what_it_does() const override {
        return L"Runs ipconfig /flushdns, arp -d *, netsh winsock reset, and netsh int ip reset cleanly in the background to repair stale sockets, LSP entries, and corrupted DNS cache.";
    }
    std::wstring on_enable_info() const override {
        return L"Flushes your DNS resolver cache and ARP table immediately, and queues a clean Winsock and TCP/IP stack reset that completes on reboot. Useful if you experience packet loss, stuck sockets, or sudden high ping after VPN/driver changes.";
    }
    std::wstring on_disable_info() const override {
        return L"One-shot network maintenance command; no revert is needed because it resets the stack back to clean Windows defaults.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Standard Windows networking repair commands. A reboot completes the Winsock/TCP-IP reset cleanly.";
    }
    Category category() const override { return Category::Network; }
    bool requires_reboot() const override { return true; }
    bool is_optional() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
