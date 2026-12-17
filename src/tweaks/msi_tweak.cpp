#include "tweaks/msi_tweak.hpp"
#include "core/pure_logic.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

#include <cfgmgr32.h>
#include <vector>

namespace maxopt {

namespace {
constexpr GUID kClassDisplay = {0x4d36e968, 0xe325, 0x11ce, {0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18}};
constexpr GUID kClassNet     = {0x4d36e972, 0xe325, 0x11ce, {0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18}};
constexpr GUID kClassUsb     = {0x36fc9e60, 0xc465, 0x11cf, {0x80, 0x56, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};

std::wstring read_msi_dev_prop(HDEVINFO info, SP_DEVINFO_DATA* data, DWORD prop) {
    DWORD needed = 0;
    SetupDiGetDeviceRegistryPropertyW(info, data, prop, nullptr, nullptr, 0, &needed);
    if (needed == 0) return {};
    std::vector<BYTE> buf(needed);
    if (!SetupDiGetDeviceRegistryPropertyW(info, data, prop, nullptr, buf.data(), needed, nullptr)) return {};
    std::wstring out(reinterpret_cast<const wchar_t*>(buf.data()), needed / sizeof(wchar_t));
    while (!out.empty() && out.back() == L'\0') out.pop_back();
    return out;
}

std::vector<std::wstring> enumerate_pci_msi_keys(bool safe_only = true) {
    std::vector<std::wstring> keys;
    const GUID classes[] = {kClassDisplay, kClassNet, kClassUsb};

    for (const auto& cls : classes) {
        UniqueDevInfo dev_info(SetupDiGetClassDevsW(&cls, L"PCI", nullptr, DIGCF_PRESENT));
        if (!dev_info) continue;

        SP_DEVINFO_DATA data{};
        data.cbSize = sizeof(data);
        for (DWORD idx = 0; SetupDiEnumDeviceInfo(dev_info.h, idx, &data); ++idx) {
            if (safe_only) {
                std::wstring desc = read_msi_dev_prop(dev_info.h, &data, SPDRP_DEVICEDESC);
                std::wstring svc  = read_msi_dev_prop(dev_info.h, &data, SPDRP_SERVICE);
                if (!logic::is_safe_msi_pci_device(desc, svc)) continue;
            }

            wchar_t instance_id[512]{};
            if (!SetupDiGetDeviceInstanceIdW(dev_info.h, &data, instance_id, 512, nullptr)) continue;

            std::wstring subkey = L"SYSTEM\\CurrentControlSet\\Enum\\";
            subkey += instance_id;
            subkey += L"\\Device Parameters\\Interrupt Management\\MessageSignaledInterruptProperties";

            HKEY raw = nullptr;
            if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, subkey.c_str(), 0, KEY_QUERY_VALUE, &raw) == ERROR_SUCCESS) {
                RegCloseKey(raw);
                keys.push_back(std::move(subkey));
            }
        }
    }
    return keys;
}
} // namespace

TweakState MsiInterruptTweak::inspect(std::wstring& detail_out) {
    auto keys = enumerate_pci_msi_keys();
    if (keys.empty()) {
        detail_out = L"No PCIe MSI-capable devices enumerated";
        return TweakState::Default;
    }

    size_t enabled = 0;
    for (const auto& k : keys) {
        auto v = reg::read_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"MSISupported");
        if (v.has_value() && *v == 1) ++enabled;
    }

    detail_out = std::to_wstring(enabled) + L"/" + std::to_wstring(keys.size()) + L" PCIe devices using MSI mode";
    if (enabled == keys.size()) return TweakState::Applied;
    if (enabled > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult MsiInterruptTweak::apply(SnapshotManager& snap) {
    auto keys = enumerate_pci_msi_keys();
    if (keys.empty()) {
        return {false, false, L"No PCIe devices found with Interrupt Management keys"};
    }

    size_t changed = 0;
    for (const auto& k : keys) {
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"MSISupported");
        auto cur = reg::read_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"MSISupported");
        if (!cur.has_value() || *cur != 1) {
            if (reg::write_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"MSISupported", 1) == ERROR_SUCCESS) {
                ++changed;
            }
        }
    }

    return {true, changed > 0, L"Enabled MSI mode on " + std::to_wstring(changed) + L" PCIe device(s) (reboot required)"};
}

TweakResult MsiInterruptTweak::revert(SnapshotManager& snap) {
    auto keys = enumerate_pci_msi_keys(false);
    size_t restored = 0;
    for (const auto& k : keys) {
        auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, k.c_str(), L"MSISupported");
        if (!rec) continue;
        if (rec->existed) {
            reg::write_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"MSISupported", rec->dword_val);
        } else {
            reg::delete_value(HKEY_LOCAL_MACHINE, k.c_str(), L"MSISupported");
        }
        ++restored;
    }
    return {true, restored > 0, L"Restored MSI settings on " + std::to_wstring(restored) + L" device(s)"};
}

} // namespace maxopt
