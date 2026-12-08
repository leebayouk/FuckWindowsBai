#include "tweaks/usb_audio_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

#include <cfgmgr32.h>
#include <vector>

namespace maxopt {

namespace {
constexpr const wchar_t* kUsbPowerProps[] = {
    L"EnhancedPowerManagementEnabled",
    L"AllowIdleIrpInD3",
    L"SelectiveSuspendEnabled"
};

std::vector<std::wstring> enumerate_usb_param_keys() {
    std::vector<std::wstring> keys;
    UniqueDevInfo dev_info(SetupDiGetClassDevsW(nullptr, L"USB", nullptr, DIGCF_ALLCLASSES | DIGCF_PRESENT));
    if (!dev_info) return keys;

    SP_DEVINFO_DATA data{};
    data.cbSize = sizeof(data);
    for (DWORD idx = 0; SetupDiEnumDeviceInfo(dev_info.h, idx, &data); ++idx) {
        wchar_t instance_id[512]{};
        if (!SetupDiGetDeviceInstanceIdW(dev_info.h, &data, instance_id, 512, nullptr)) continue;

        std::wstring subkey = L"SYSTEM\\CurrentControlSet\\Enum\\";
        subkey += instance_id;
        subkey += L"\\Device Parameters";

        bool has_any = false;
        for (const wchar_t* prop : kUsbPowerProps) {
            if (reg::read_dword(HKEY_LOCAL_MACHINE, subkey.c_str(), prop).has_value()) {
                has_any = true;
                break;
            }
        }
        if (has_any) keys.push_back(std::move(subkey));
    }
    return keys;
}
} // namespace

TweakState UsbPowerLatencyTweak::inspect(std::wstring& detail_out) {
    auto keys = enumerate_usb_param_keys();
    if (keys.empty()) {
        detail_out = L"No USB power-saving keys present";
        return TweakState::Applied;
    }

    size_t total_props = 0;
    size_t off_props = 0;
    for (const auto& k : keys) {
        for (const wchar_t* p : kUsbPowerProps) {
            auto v = reg::read_dword(HKEY_LOCAL_MACHINE, k.c_str(), p);
            if (!v) continue;
            ++total_props;
            if (*v == 0) ++off_props;
        }
    }

    detail_out = std::to_wstring(off_props) + L"/" + std::to_wstring(total_props) + L" USB power-saving flags disabled";
    if (total_props == 0 || off_props == total_props) return TweakState::Applied;
    if (off_props > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult UsbPowerLatencyTweak::apply(SnapshotManager& snap) {
    auto keys = enumerate_usb_param_keys();
    size_t changed = 0;
    for (const auto& k : keys) {
        for (const wchar_t* p : kUsbPowerProps) {
            auto cur = reg::read_dword(HKEY_LOCAL_MACHINE, k.c_str(), p);
            if (!cur) continue;
            snap.record_reg_dword(HKEY_LOCAL_MACHINE, k.c_str(), p);
            if (*cur != 0 && reg::write_dword(HKEY_LOCAL_MACHINE, k.c_str(), p, 0) == ERROR_SUCCESS) {
                ++changed;
            }
        }
    }
    return {true, changed > 0, L"Disabled " + std::to_wstring(changed) + L" USB power-saving flag(s) (reboot required)"};
}

TweakResult UsbPowerLatencyTweak::revert(SnapshotManager& snap) {
    auto keys = enumerate_usb_param_keys();
    size_t restored = 0;
    for (const auto& k : keys) {
        for (const wchar_t* p : kUsbPowerProps) {
            auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, k.c_str(), p);
            if (rec && rec->existed) {
                reg::write_dword(HKEY_LOCAL_MACHINE, k.c_str(), p, rec->dword_val);
                ++restored;
            }
        }
    }
    return {true, restored > 0, L"Restored " + std::to_wstring(restored) + L" USB power-saving flag(s)"};
}

} // namespace maxopt
