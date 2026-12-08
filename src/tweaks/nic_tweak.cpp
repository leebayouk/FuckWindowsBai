#include <winsock2.h>
#include <iphlpapi.h>

#include "tweaks/nic_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

#include <vector>

namespace maxopt {

namespace {
constexpr wchar_t kNicClassRoot[] = L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e972-e325-11ce-bfc1-08002be10318}";
constexpr const wchar_t* kNicDisableProps[] = {
    L"*EEE",
    L"EEELinkAdvertisement",
    L"*InterruptModeration",
    L"*FlowControl",
    L"PowerSavingMode",
    L"EnableGreenEthernet"
};

std::vector<std::wstring> active_adapter_guids() {
    std::vector<std::wstring> guids;
    ULONG sz = 16384;
    std::vector<BYTE> buf(sz);
    ULONG rc = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST, nullptr,
                                    reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data()), &sz);
    if (rc == ERROR_BUFFER_OVERFLOW) {
        buf.resize(sz);
        rc = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST, nullptr,
                                  reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data()), &sz);
    }
    if (rc != ERROR_SUCCESS) return guids;

    for (auto* cur = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data()); cur; cur = cur->Next) {
        if (cur->OperStatus != IfOperStatusUp) continue;
        if (cur->IfType != IF_TYPE_ETHERNET_CSMACD && cur->IfType != IF_TYPE_IEEE80211) continue;
        if (!cur->AdapterName) continue;

        int wlen = MultiByteToWideChar(CP_UTF8, 0, cur->AdapterName, -1, nullptr, 0);
        if (wlen > 1) {
            std::wstring g(static_cast<size_t>(wlen), L'\0');
            MultiByteToWideChar(CP_UTF8, 0, cur->AdapterName, -1, g.data(), wlen);
            if (!g.empty() && g.back() == L'\0') g.pop_back();
            guids.push_back(std::move(g));
        }
    }
    return guids;
}

std::vector<std::wstring> matching_nic_class_keys(const std::vector<std::wstring>& guids) {
    std::vector<std::wstring> out;
    HKEY raw = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kNicClassRoot, 0, KEY_ENUMERATE_SUB_KEYS, &raw) != ERROR_SUCCESS) return out;
    UniqueHKey root(raw);

    wchar_t sub[64]{};
    for (DWORD i = 0; ; ++i) {
        DWORD len = 64;
        if (RegEnumKeyExW(root.k, i, sub, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        std::wstring full = std::wstring(kNicClassRoot) + L"\\" + sub;
        auto cfg_id = reg::read_string(HKEY_LOCAL_MACHINE, full.c_str(), L"NetCfgInstanceId");
        if (!cfg_id) continue;
        for (const auto& g : guids) {
            if (_wcsicmp(cfg_id->c_str(), g.c_str()) == 0) {
                out.push_back(std::move(full));
                break;
            }
        }
    }
    return out;
}
} // namespace

TweakState NicLatencyTweak::inspect(std::wstring& detail_out) {
    auto guids = active_adapter_guids();
    if (guids.empty()) {
        detail_out = L"No active Ethernet/Wi-Fi adapter detected";
        return TweakState::Default;
    }

    size_t tuned = 0;
    for (const auto& g : guids) {
        std::wstring tcp_key = L"SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces\\" + g;
        auto ack = reg::read_dword(HKEY_LOCAL_MACHINE, tcp_key.c_str(), L"TcpAckFrequency");
        auto nodelay = reg::read_dword(HKEY_LOCAL_MACHINE, tcp_key.c_str(), L"TCPNoDelay");
        if (ack && *ack == 1 && nodelay && *nodelay == 1) ++tuned;
    }

    detail_out = std::to_wstring(tuned) + L"/" + std::to_wstring(guids.size()) + L" active NIC(s) low-latency tuned";
    if (tuned == guids.size()) return TweakState::Applied;
    if (tuned > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult NicLatencyTweak::apply(SnapshotManager& snap) {
    auto guids = active_adapter_guids();
    if (guids.empty()) {
        return {false, false, L"No active Ethernet/Wi-Fi adapter found"};
    }

    for (const auto& g : guids) {
        std::wstring tcp_key = L"SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces\\" + g;
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, tcp_key.c_str(), L"TcpAckFrequency");
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, tcp_key.c_str(), L"TCPNoDelay");
        reg::write_dword(HKEY_LOCAL_MACHINE, tcp_key.c_str(), L"TcpAckFrequency", 1);
        reg::write_dword(HKEY_LOCAL_MACHINE, tcp_key.c_str(), L"TCPNoDelay", 1);
    }

    size_t props_tuned = 0;
    for (const auto& cls_key : matching_nic_class_keys(guids)) {
        for (const wchar_t* prop : kNicDisableProps) {
            if (reg::read_string(HKEY_LOCAL_MACHINE, cls_key.c_str(), prop).has_value()) {
                snap.record_reg_string(HKEY_LOCAL_MACHINE, cls_key.c_str(), prop);
                if (reg::write_string(HKEY_LOCAL_MACHINE, cls_key.c_str(), prop, L"0") == ERROR_SUCCESS) {
                    ++props_tuned;
                }
            }
        }
    }

    return {true, true, L"Tuned " + std::to_wstring(guids.size()) + L" adapter(s) and " +
                        std::to_wstring(props_tuned) + L" driver power/moderation key(s)"};
}

TweakResult NicLatencyTweak::revert(SnapshotManager& snap) {
    auto guids = active_adapter_guids();
    for (const auto& g : guids) {
        std::wstring tcp_key = L"SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces\\" + g;
        for (const wchar_t* v : {L"TcpAckFrequency", L"TCPNoDelay"}) {
            auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, tcp_key.c_str(), v);
            if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, tcp_key.c_str(), v, rec->dword_val);
            else reg::delete_value(HKEY_LOCAL_MACHINE, tcp_key.c_str(), v);
        }
    }

    for (const auto& cls_key : matching_nic_class_keys(guids)) {
        for (const wchar_t* prop : kNicDisableProps) {
            auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, cls_key.c_str(), prop);
            if (rec && rec->existed) {
                reg::write_string(HKEY_LOCAL_MACHINE, cls_key.c_str(), prop, rec->str_val);
            }
        }
    }
    return {true, true, L"Active NIC parameters restored from snapshot"};
}

} // namespace maxopt
