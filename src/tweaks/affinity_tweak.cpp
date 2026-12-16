#include "tweaks/affinity_tweak.hpp"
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

std::vector<std::wstring> enumerate_pci_affinity_keys(bool include_net = false) {
    std::vector<std::wstring> keys;
    std::vector<GUID> classes = {kClassDisplay, kClassUsb};
    if (include_net) classes.push_back(kClassNet);

    for (const auto& cls : classes) {
        UniqueDevInfo dev_info(SetupDiGetClassDevsW(&cls, L"PCI", nullptr, DIGCF_PRESENT));
        if (!dev_info) continue;

        SP_DEVINFO_DATA data{};
        data.cbSize = sizeof(data);
        for (DWORD idx = 0; SetupDiEnumDeviceInfo(dev_info.h, idx, &data); ++idx) {
            wchar_t instance_id[512]{};
            if (!SetupDiGetDeviceInstanceIdW(dev_info.h, &data, instance_id, 512, nullptr)) continue;

            std::wstring irq_root = L"SYSTEM\\CurrentControlSet\\Enum\\";
            irq_root += instance_id;
            irq_root += L"\\Device Parameters\\Interrupt Management";

            HKEY raw = nullptr;
            if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, irq_root.c_str(), 0, KEY_QUERY_VALUE, &raw) == ERROR_SUCCESS) {
                RegCloseKey(raw);
                keys.push_back(irq_root + L"\\Affinity Policy");
            }
        }
    }
    return keys;
}

LONG write_binary(HKEY root, const wchar_t* subkey, const wchar_t* value, const BYTE* data, DWORD len) {
    HKEY raw = nullptr;
    LONG rc = RegCreateKeyExW(root, subkey, 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr, &raw, nullptr);
    if (rc != ERROR_SUCCESS) return rc;
    UniqueHKey key(raw);
    return RegSetValueExW(key.k, value, 0, REG_BINARY, data, len);
}
} // namespace

TweakState InterruptAffinityTweak::inspect(std::wstring& detail_out) {
    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    if (si.dwNumberOfProcessors < 4) {
        detail_out = L"Requires 4+ logical CPUs (detected " + std::to_wstring(si.dwNumberOfProcessors) + L")";
        return TweakState::Default;
    }

    auto keys = enumerate_pci_affinity_keys();
    if (keys.empty()) {
        detail_out = L"No PCIe Interrupt Management devices found";
        return TweakState::Default;
    }

    size_t pinned = 0;
    for (const auto& k : keys) {
        auto pol = reg::read_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"DevicePolicy");
        if (pol && *pol == 4) ++pinned;
    }

    detail_out = std::to_wstring(pinned) + L"/" + std::to_wstring(keys.size()) + L" PCIe device(s) pinned off Core 0";
    if (pinned == keys.size()) return TweakState::Applied;
    if (pinned > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult InterruptAffinityTweak::apply(SnapshotManager& snap) {
    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    if (si.dwNumberOfProcessors < 4) {
        return {false, false, L"Skipped: requires at least 4 logical CPUs for dedicated IRQ affinity"};
    }

    auto keys = enumerate_pci_affinity_keys();
    if (keys.empty()) {
        return {false, false, L"No PCIe devices with Interrupt Management found"};
    }

    size_t changed = 0;
    for (size_t i = 0; i < keys.size(); ++i) {
        const auto& k = keys[i];
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"DevicePolicy");
        snap.record_reg_binary(HKEY_LOCAL_MACHINE, k.c_str(), L"AssignmentSetOverride");
        unsigned int core = logic::pick_irq_core(si.dwNumberOfProcessors, static_cast<unsigned int>(i));
        auto mask_bytes = logic::encode_affinity_mask(core);
        if (reg::write_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"DevicePolicy", 4) == ERROR_SUCCESS &&
            write_binary(HKEY_LOCAL_MACHINE, k.c_str(), L"AssignmentSetOverride", mask_bytes.data(), 8) == ERROR_SUCCESS) {
            ++changed;
        }
    }

    return {changed > 0, true, L"Pinned " + std::to_wstring(changed) + L" PCIe device IRQ(s) off Core 0 (reboot required)"};
}

TweakResult InterruptAffinityTweak::revert(SnapshotManager& snap) {
    auto keys = enumerate_pci_affinity_keys(true);
    size_t restored = 0;
    for (const auto& k : keys) {
        auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, k.c_str(), L"DevicePolicy");
        if (rec && rec->existed) {
            reg::write_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"DevicePolicy", rec->dword_val);
        } else {
            reg::delete_value(HKEY_LOCAL_MACHINE, k.c_str(), L"DevicePolicy");
        }
        if (auto brec = snap.find_reg(HKEY_LOCAL_MACHINE, k.c_str(), L"AssignmentSetOverride"); brec && brec->existed && !brec->bin_val.empty()) {
            reg::write_binary(HKEY_LOCAL_MACHINE, k.c_str(), L"AssignmentSetOverride", brec->bin_val);
        } else {
            reg::delete_value(HKEY_LOCAL_MACHINE, k.c_str(), L"AssignmentSetOverride");
        }
        ++restored;
    }
    return {true, restored > 0, L"Restored default Windows IRQ affinity on " + std::to_wstring(restored) + L" device(s)"};
}

} // namespace maxopt
