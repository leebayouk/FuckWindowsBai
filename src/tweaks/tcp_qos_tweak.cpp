#include "tweaks/tcp_qos_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
struct NetRule {
    const wchar_t* subkey;
    const wchar_t* value;
    DWORD target;
};

const NetRule kNetRules[] = {
    {L"SOFTWARE\\Policies\\Microsoft\\Windows\\Psched", L"NonBestEffortLimit", 0},
    {L"SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters", L"DefaultTTL", 64},
    {L"SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters", L"MaxUserPort", 65534},
    {L"SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters", L"TcpTimedWaitDelay", 30}
};
} // namespace

TweakState TcpQosTweak::inspect(std::wstring& detail_out) {
    size_t hits = 0;
    constexpr size_t total = sizeof(kNetRules) / sizeof(kNetRules[0]);
    for (const auto& r : kNetRules) {
        auto v = reg::read_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value);
        if (v && *v == r.target) ++hits;
    }
    detail_out = std::to_wstring(hits) + L"/" + std::to_wstring(total) + L" TCP/QoS parameters tuned";
    if (hits == total) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult TcpQosTweak::apply(SnapshotManager& snap) {
    size_t ok = 0;
    for (const auto& r : kNetRules) {
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value);
        if (reg::write_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value, r.target) == ERROR_SUCCESS) ++ok;
    }
    return {ok > 0, true, L"Applied " + std::to_wstring(ok) + L"/4 TCP/IP & QoS settings (reboot required)"};
}

TweakResult TcpQosTweak::revert(SnapshotManager& snap) {
    size_t restored = 0;
    for (const auto& r : kNetRules) {
        auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, r.subkey, r.value);
        if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value, rec->dword_val);
        else reg::delete_value(HKEY_LOCAL_MACHINE, r.subkey, r.value);
        ++restored;
    }
    return {true, true, L"Reverted " + std::to_wstring(restored) + L" TCP/IP & QoS settings"};
}

} // namespace maxopt
