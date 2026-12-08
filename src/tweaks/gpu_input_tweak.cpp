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

const DwordEntry kGpuRules[] = {
    {HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers", L"HwSchMode", 2},
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\Dwm", L"OverlayTestMode", 5},
    {HKEY_CURRENT_USER,  L"System\\GameConfigStore", L"GameDVR_FSEBehaviorMode", 2},
    {HKEY_CURRENT_USER,  L"System\\GameConfigStore", L"GameDVR_HonorUserFSEBehaviorMode", 1},
    {HKEY_CURRENT_USER,  L"System\\GameConfigStore", L"GameDVR_DXGIHonorFSEWindowsCompatible", 1},
    {HKEY_CURRENT_USER,  L"System\\GameConfigStore", L"GameDVR_EFSEFeatureFlags", 0}
};

const StrEntry kInputStrRules[] = {
    {HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseSpeed", L"0"},
    {HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseThreshold1", L"0"},
    {HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseThreshold2", L"0"},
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
    return {ok > 0, true, L"Applied " + std::to_wstring(ok) + L"/6 GPU HAGS, MPO-Off & DXGI tweaks (reboot required)"};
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
    int mouse_params[3] = {0, 0, 0};
    SystemParametersInfoW(SPI_SETMOUSE, 0, mouse_params, SPIF_SENDCHANGE);
    return {ok > 0, true, L"Applied " + std::to_wstring(ok) + L"/7 mouse/keyboard raw input tweaks (reboot for HID queue)"};
}

TweakResult InputLatencyTweak::revert(SnapshotManager& snap) {
    const wchar_t* stock_defaults[] = {L"1", L"6", L"10", L"1", L"31"};
    int mouse_params[3] = {6, 10, 1};
    for (size_t i = 0; i < sizeof(kInputStrRules) / sizeof(kInputStrRules[0]); ++i) {
        const auto& r = kInputStrRules[i];
        auto rec = snap.find_reg(r.root, r.subkey, r.value);
        std::wstring val = (rec && rec->existed) ? rec->str_val : stock_defaults[i];
        reg::write_string(r.root, r.subkey, r.value, val);
        if (i == 0) mouse_params[2] = _wtoi(val.c_str());
        else if (i == 1) mouse_params[0] = _wtoi(val.c_str());
        else if (i == 2) mouse_params[1] = _wtoi(val.c_str());
    }
    SystemParametersInfoW(SPI_SETMOUSE, 0, mouse_params, SPIF_SENDCHANGE);
    for (const auto& r : kInputDwordRules) {
        auto rec = snap.find_reg(r.root, r.subkey, r.value);
        if (rec && rec->existed) reg::write_dword(r.root, r.subkey, r.value, rec->dword_val);
        else reg::write_dword(r.root, r.subkey, r.value, 100);
    }
    return {true, true, L"Restored mouse/keyboard settings from snapshot"};
}

} // namespace maxopt
