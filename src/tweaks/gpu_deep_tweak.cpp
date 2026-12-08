#include "tweaks/gpu_deep_tweak.hpp"
#include "core/pure_logic.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

#include <vector>

namespace maxopt {

namespace {
constexpr wchar_t kDispRoot[] =
    L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}";
constexpr wchar_t kGfxSched[] = L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers\\Scheduler";

struct VendorAdapters {
    std::vector<std::wstring> nvidia;
    std::vector<std::wstring> amd;
};

VendorAdapters scan_adapters() {
    VendorAdapters va;
    HKEY raw = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kDispRoot, 0, KEY_ENUMERATE_SUB_KEYS, &raw) != ERROR_SUCCESS) return va;
    UniqueHKey root(raw);

    wchar_t sub[64]{};
    for (DWORD i = 0; ; ++i) {
        DWORD len = 64;
        if (RegEnumKeyExW(root.k, i, sub, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        if (len != 4 || sub[0] < L'0' || sub[0] > L'9') continue;
        std::wstring full = std::wstring(kDispRoot) + L"\\" + sub;
        auto prov = reg::read_string(HKEY_LOCAL_MACHINE, full.c_str(), L"ProviderName").value_or(L"");
        auto mid  = reg::read_string(HKEY_LOCAL_MACHINE, full.c_str(), L"MatchingDeviceId").value_or(L"");
        if (logic::is_nvidia_adapter_match(prov, mid)) va.nvidia.push_back(full);
        else if (logic::is_amd_adapter_match(prov, mid)) va.amd.push_back(full);
    }
    return va;
}
} // namespace

TweakState GpuDeepRegistryTweak::inspect(std::wstring& detail_out) {
    auto va = scan_adapters();
    if (va.nvidia.empty() && va.amd.empty()) {
        detail_out = L"No NVIDIA or AMD discrete GPU detected";
        return TweakState::Default;
    }

    size_t hits = 0;
    size_t total = 0;
    if (!va.nvidia.empty()) {
        total += 2;
        auto pre = reg::read_dword(HKEY_LOCAL_MACHINE, kGfxSched, L"EnablePreemption");
        auto hdcp = reg::read_dword(HKEY_LOCAL_MACHINE, va.nvidia[0].c_str(), L"RMHdcpKeyglobZero");
        if (pre && *pre == 0) ++hits;
        if (hdcp && *hdcp == 1) ++hits;
    }
    if (!va.amd.empty()) {
        total += 1;
        auto dma = reg::read_dword(HKEY_LOCAL_MACHINE, va.amd[0].c_str(), L"DalAllowDirectMemoryAccessTrig");
        if (dma && *dma == 1) ++hits;
    }
    detail_out = std::to_wstring(hits) + L"/" + std::to_wstring(total) + L" deep GPU latency flags set";
    if (total > 0 && hits == total) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult GpuDeepRegistryTweak::apply(SnapshotManager& snap) {
    auto va = scan_adapters();
    if (va.nvidia.empty() && va.amd.empty()) {
        return {true, false, L"No NVIDIA/AMD GPU detected; skipped"};
    }

    size_t changed = 0;
    if (!va.nvidia.empty()) {
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, kGfxSched, L"EnablePreemption");
        if (reg::write_dword(HKEY_LOCAL_MACHINE, kGfxSched, L"EnablePreemption", 0) == ERROR_SUCCESS) ++changed;
        for (const auto& k : va.nvidia) {
            snap.record_reg_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"RMHdcpKeyglobZero");
            snap.record_reg_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"EnableTiledDisplay");
            if (reg::write_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"RMHdcpKeyglobZero", 1) == ERROR_SUCCESS) ++changed;
            reg::write_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"EnableTiledDisplay", 0);
        }
    }
    for (const auto& k : va.amd) {
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"DalAllowDirectMemoryAccessTrig");
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"PP_ThermalAutoThrottlingEnable");
        if (reg::write_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"DalAllowDirectMemoryAccessTrig", 1) == ERROR_SUCCESS) ++changed;
        reg::write_dword(HKEY_LOCAL_MACHINE, k.c_str(), L"PP_ThermalAutoThrottlingEnable", 0);
    }
    return {changed > 0, true, L"Applied " + std::to_wstring(changed) + L" deep GPU driver latency flag(s) (reboot required)"};
}

TweakResult GpuDeepRegistryTweak::revert(SnapshotManager& snap) {
    auto va = scan_adapters();
    auto restore = [&](const wchar_t* key, const wchar_t* val) {
        auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, key, val);
        if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, key, val, rec->dword_val);
        else reg::delete_value(HKEY_LOCAL_MACHINE, key, val);
    };
    if (!va.nvidia.empty()) {
        restore(kGfxSched, L"EnablePreemption");
        for (const auto& k : va.nvidia) {
            restore(k.c_str(), L"RMHdcpKeyglobZero");
            restore(k.c_str(), L"EnableTiledDisplay");
        }
    }
    for (const auto& k : va.amd) {
        restore(k.c_str(), L"DalAllowDirectMemoryAccessTrig");
        restore(k.c_str(), L"PP_ThermalAutoThrottlingEnable");
    }
    return {true, true, L"Reverted deep GPU driver latency settings (reboot required)"};
}

} // namespace maxopt
