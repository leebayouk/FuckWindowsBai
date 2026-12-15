#include "tweaks/gpu_input_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
struct DwordEntry {
    HKEY root;
    const wchar_t* subkey;
    const wchar_t* value;
    DWORD target;
};

struct StrEntry {
    HKEY root;
    const wchar_t* subkey;
    const wchar_t* value;
    const wchar_t* target;
};

constexpr wchar_t kHagsKey[] = L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers";

const DwordEntry kGpuRules[] = {
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\Dwm", L"OverlayTestMode", 5},
    {HKEY_CURRENT_USER,  L"System\\GameConfigStore", L"GameDVR_FSEBehaviorMode", 2},
    {HKEY_CURRENT_USER,  L"System\\GameConfigStore", L"GameDVR_HonorUserFSEBehaviorMode", 1},
    {HKEY_CURRENT_USER,  L"System\\GameConfigStore", L"GameDVR_DXGIHonorFSEWindowsCompatible", 1},
    {HKEY_CURRENT_USER,  L"System\\GameConfigStore", L"GameDVR_EFSEFeatureFlags", 0}
};

const StrEntry kInputStrRules[] = {
    {HKEY_CURRENT_USER, L"Control Panel\\Keyboard", L"KeyboardDelay", L"0"},
    {HKEY_CURRENT_USER, L"Control Panel\\Keyboard", L"KeyboardSpeed", L"31"}
};

const DwordEntry kInputDwordRules[] = {
    {HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\mouclass\\Parameters", L"MouseDataQueueSize", 20},
    {HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\kbdclass\\Parameters", L"KeyboardDataQueueSize", 20}
};
} // namespace

TweakState GpuLatencyTweak::inspect(std::wstring& detail_out) {
    size_t hits = 0;
    constexpr size_t total = sizeof(kGpuRules) / sizeof(kGpuRules[0]);
    for (const auto& r : kGpuRules) {
        auto v = reg::read_dword(r.root, r.subkey, r.value);
        if (v && *v == r.target) ++hits;
    }
    detail_out = std::to_wstring(hits) + L"/" + std::to_wstring(total) + L" GPU/DWM latency parameters set";
    if (hits == total) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult GpuLatencyTweak::apply(SnapshotManager& snap) {
    size_t ok = 0;
    for (const auto& r : kGpuRules) {
        snap.record_reg_dword(r.root, r.subkey, r.value);
        if (reg::write_dword(r.root, r.subkey, r.value, r.target) == ERROR_SUCCESS) ++ok;
    }
    return {ok > 0, true, L"Applied " + std::to_wstring(ok) + L"/5 DWM MPO-Off & DXGI tweaks (reboot required)"};
}

TweakResult GpuLatencyTweak::revert(SnapshotManager& snap) {
    size_t restored = 0;
    for (const auto& r : kGpuRules) {
        auto rec = snap.find_reg(r.root, r.subkey, r.value);
        if (rec && rec->existed) reg::write_dword(r.root, r.subkey, r.value, rec->dword_val);
        else reg::delete_value(r.root, r.subkey, r.value);
        ++restored;
    }
    return {true, true, L"Reverted " + std::to_wstring(restored) + L" GPU/DWM settings"};
}

TweakState InputLatencyTweak::inspect(std::wstring& detail_out) {
    size_t hits = 0;
    constexpr size_t total = (sizeof(kInputStrRules) / sizeof(kInputStrRules[0])) +
                             (sizeof(kInputDwordRules) / sizeof(kInputDwordRules[0]));
    for (const auto& r : kInputStrRules) {
        auto v = reg::read_string(r.root, r.subkey, r.value);
        if (v && *v == r.target) ++hits;
    }
    for (const auto& r : kInputDwordRules) {
        auto v = reg::read_dword(r.root, r.subkey, r.value);
        if (v && *v == r.target) ++hits;
    }
    detail_out = std::to_wstring(hits) + L"/" + std::to_wstring(total) + L" raw input & HID queue settings tuned";
    if (hits == total) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult InputLatencyTweak::apply(SnapshotManager& snap) {
    size_t ok = 0;
    for (const auto& r : kInputStrRules) {
        snap.record_reg_string(r.root, r.subkey, r.value);
        if (reg::write_string(r.root, r.subkey, r.value, r.target) == ERROR_SUCCESS) ++ok;
    }
    for (const auto& r : kInputDwordRules) {
        snap.record_reg_dword(r.root, r.subkey, r.value);
        if (reg::write_dword(r.root, r.subkey, r.value, r.target) == ERROR_SUCCESS) ++ok;
    }
    return {ok > 0, true, L"Applied " + std::to_wstring(ok) + L"/4 keyboard & HID queue tweaks (Enhance Pointer Precision untouched; reboot for HID queue)"};
}

TweakResult InputLatencyTweak::revert(SnapshotManager& snap) {
    const wchar_t* stock_defaults[] = {L"1", L"31"};
    for (size_t i = 0; i < sizeof(kInputStrRules) / sizeof(kInputStrRules[0]); ++i) {
        const auto& r = kInputStrRules[i];
        auto rec = snap.find_reg(r.root, r.subkey, r.value);
        std::wstring val = (rec && rec->existed) ? rec->str_val : stock_defaults[i];
        reg::write_string(r.root, r.subkey, r.value, val);
    }
    for (const auto& r : kInputDwordRules) {
        auto rec = snap.find_reg(r.root, r.subkey, r.value);
        if (rec && rec->existed) reg::write_dword(r.root, r.subkey, r.value, rec->dword_val);
        else reg::write_dword(r.root, r.subkey, r.value, 100);
    }
    return {true, true, L"Restored keyboard & HID queue settings from snapshot"};
}


TweakState GpuHagsTweak::inspect(std::wstring& detail_out) {
    auto v = reg::read_dword(HKEY_LOCAL_MACHINE, kHagsKey, L"HwSchMode");
    if (v && *v == 2) {
        detail_out = L"Hardware-Accelerated GPU Scheduling (HwSchMode=2) enabled";
        return TweakState::Applied;
    }
    detail_out = L"HAGS disabled or default (test separately if DX12 titles stutter)";
    return TweakState::Default;
}

TweakResult GpuHagsTweak::apply(SnapshotManager& snap) {
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kHagsKey, L"HwSchMode");
    LONG rc = reg::write_dword(HKEY_LOCAL_MACHINE, kHagsKey, L"HwSchMode", 2);
    if (rc != ERROR_SUCCESS) {
        return {false, false, L"HwSchMode write failed: " + reg::format_win32_error(static_cast<DWORD>(rc))};
    }
    return {true, true, L"Enabled Hardware-Accelerated GPU Scheduling (HwSchMode=2) - Reboot required"};
}

TweakResult GpuHagsTweak::revert(SnapshotManager& snap) {
    auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, kHagsKey, L"HwSchMode");
    DWORD val = (rec && rec->existed) ? rec->dword_val : 1;
    reg::write_dword(HKEY_LOCAL_MACHINE, kHagsKey, L"HwSchMode", val);
    return {true, true, L"Restored Hardware-Accelerated GPU Scheduling (HwSchMode=" + std::to_wstring(val) + L") - Reboot required"};
}

} // namespace maxopt
