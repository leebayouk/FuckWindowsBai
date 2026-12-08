#include "tweaks/net_deep_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
struct DeepNetRule {
    const wchar_t* subkey;
    const wchar_t* value;
    DWORD target;
    bool has_default;
    DWORD fallback;
};

const DeepNetRule kDeepNetRules[] = {
    {L"SYSTEM\\CurrentControlSet\\Services\\Ndu", L"Start", 4, true, 2},
    {L"SYSTEM\\CurrentControlSet\\Services\\AFD\\Parameters", L"FastSendDatagramThreshold", 1500, false, 0},
    {L"SYSTEM\\CurrentControlSet\\Services\\AFD\\Parameters", L"FastCopyReceiveThreshold", 1500, false, 0},
    {L"SYSTEM\\CurrentControlSet\\Services\\AFD\\Parameters", L"DoNotHoldNicBuffers", 1, false, 0},
    {L"SYSTEM\\CurrentControlSet\\Services\\LanmanWorkstation\\Parameters", L"DisableBandwidthThrottling", 1, false, 0},
    {L"SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters", L"EnableICMPRedirect", 0, true, 1}
};
} // namespace

TweakState NetworkDeepStackTweak::inspect(std::wstring& detail_out) {
    size_t hits = 0;
    constexpr size_t total = sizeof(kDeepNetRules) / sizeof(kDeepNetRules[0]);
    for (const auto& r : kDeepNetRules) {
        auto v = reg::read_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value);
        if (v && *v == r.target) ++hits;
    }
    detail_out = std::to_wstring(hits) + L"/" + std::to_wstring(total) + L" NDU & AFD UDP fast-path settings active";
    if (hits == total) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult NetworkDeepStackTweak::apply(SnapshotManager& snap) {
    size_t ok = 0;
    for (const auto& r : kDeepNetRules) {
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value);
        if (reg::write_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value, r.target) == ERROR_SUCCESS) ++ok;
    }
    return {ok > 0, true, L"Disabled NDU driver & applied AFD UDP fast-path (" + std::to_wstring(ok) + L"/6 keys; reboot required)"};
}

TweakResult NetworkDeepStackTweak::revert(SnapshotManager& snap) {
    for (const auto& r : kDeepNetRules) {
        auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, r.subkey, r.value);
        if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value, rec->dword_val);
        else if (r.has_default) reg::write_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value, r.fallback);
        else reg::delete_value(HKEY_LOCAL_MACHINE, r.subkey, r.value);
    }
    return {true, true, L"Restored NDU driver and AFD network stack defaults (reboot required)"};
}

} // namespace maxopt
