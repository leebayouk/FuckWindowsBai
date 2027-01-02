#include "tweaks/power_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

#include <powrprof.h>
#include <objbase.h>

namespace maxopt {

namespace {
constexpr GUID kHighPerfGuid = {0x8c5e7fda, 0xe8bf, 0x4a96, {0x9a, 0x85, 0xa6, 0xe2, 0x3a, 0x8c, 0x63, 0x5c}};
constexpr GUID kBalancedGuid = {0x381b4222, 0xf694, 0x41f0, {0x96, 0x85, 0xff, 0x5b, 0xb2, 0x60, 0xdf, 0x2e}};
constexpr GUID kCustomSchemeGuid = {0x7e4c9a11, 0x42b0, 0x4f3d, {0x9c, 0x11, 0x5a, 0x22, 0x99, 0x01, 0x88, 0x77}};
constexpr GUID kOverlayBestPerf  = {0xded574b5, 0x45a0, 0x4f42, {0x87, 0x37, 0x46, 0x34, 0x5c, 0x09, 0xc2, 0x38}};
constexpr GUID kOverlayDefault   = {0x00000000, 0x0000, 0x0000, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}};
constexpr wchar_t kFwbStateKey[] = L"SOFTWARE\\FuckWindowsBai";
constexpr wchar_t kOrigOverlayVal[] = L"OriginalPowerOverlayGuid";

using FnPowerGetEffectiveOverlayScheme = DWORD(WINAPI*)(GUID*);
using FnPowerSetActiveOverlayScheme    = DWORD(WINAPI*)(const GUID*);

void set_win11_power_overlay(bool enable_best_perf) {
    HMODULE mod = GetModuleHandleW(L"powrprof.dll");
    if (!mod) mod = LoadLibraryW(L"powrprof.dll");
    if (!mod) return;
    auto fn_get = reinterpret_cast<FnPowerGetEffectiveOverlayScheme>(GetProcAddress(mod, "PowerGetEffectiveOverlayScheme"));
    auto fn_set = reinterpret_cast<FnPowerSetActiveOverlayScheme>(GetProcAddress(mod, "PowerSetActiveOverlayScheme"));
    if (!fn_set) return;
    if (enable_best_perf) {
        if (fn_get && !reg::read_string(HKEY_LOCAL_MACHINE, kFwbStateKey, kOrigOverlayVal).has_value()) {
            GUID cur{};
            if (fn_get(&cur) == ERROR_SUCCESS && !IsEqualGUID(cur, kOverlayBestPerf)) {
                wchar_t gbuf[64]{};
                StringFromGUID2(cur, gbuf, 64);
                reg::write_string(HKEY_LOCAL_MACHINE, kFwbStateKey, kOrigOverlayVal, gbuf);
            }
        }
        fn_set(&kOverlayBestPerf);
    } else {
        GUID restore = kOverlayDefault;
        if (auto saved = reg::read_string(HKEY_LOCAL_MACHINE, kFwbStateKey, kOrigOverlayVal); saved && !saved->empty()) {
            CLSIDFromString(saved->c_str(), &restore);
        }
        fn_set(&restore);
        reg::delete_value(HKEY_LOCAL_MACHINE, kFwbStateKey, kOrigOverlayVal);
    }
}

constexpr GUID kSubProc = {0x54533251, 0x82be, 0x4824, {0x96, 0xc1, 0x47, 0xb6, 0x0b, 0x74, 0x0d, 0x00}};
constexpr GUID kCoreParkMin = {0x0cc5b647, 0xc1df, 0x4637, {0x89, 0x1a, 0xde, 0xc3, 0x5c, 0x31, 0x85, 0x83}};
constexpr GUID kProcMinState = {0x893dee8e, 0x2bef, 0x41e0, {0x89, 0xc6, 0xb5, 0x5d, 0x09, 0x29, 0x96, 0x4c}};
constexpr GUID kProcMaxState = {0xbc5038f7, 0x23e0, 0x4960, {0x96, 0xda, 0x33, 0xab, 0xaf, 0x59, 0x35, 0xec}};

constexpr GUID kSubPcie = {0x501a4d13, 0x42af, 0x4429, {0x9f, 0xd1, 0xa8, 0x21, 0x8c, 0x26, 0x8e, 0x20}};
constexpr GUID kPcieAspm = {0xee12f906, 0xd277, 0x404b, {0xb6, 0xda, 0xe5, 0xfa, 0x1a, 0x57, 0x6d, 0xf5}};

constexpr GUID kSubUsb = {0x2a737441, 0x1930, 0x4402, {0x8d, 0x77, 0xb2, 0xbe, 0xbb, 0xa3, 0x08, 0xa3}};
constexpr GUID kUsbSuspend = {0x48e6b7a6, 0x50f5, 0x4782, {0xa5, 0xd4, 0x53, 0xbb, 0x8f, 0x07, 0xe2, 0x26}};

constexpr wchar_t kPrioritySubkey[] = L"SYSTEM\\CurrentControlSet\\Control\\PriorityControl";
constexpr wchar_t kPriorityVal[] = L"Win32PrioritySeparation";

std::wstring guid_to_str(const GUID& g) {
    wchar_t buf[64]{};
    StringFromGUID2(g, buf, 64);
    return buf;
}

bool str_to_guid(const std::wstring& s, GUID& out) {
    return SUCCEEDED(CLSIDFromString(s.c_str(), &out));
}
} // namespace

TweakState PowerPlanTweak::inspect(std::wstring& detail_out) {
    GUID* active = nullptr;
    bool plan_active = false;
    if (PowerGetActiveScheme(nullptr, &active) == ERROR_SUCCESS && active) {
        plan_active = (IsEqualGUID(*active, kCustomSchemeGuid) != 0);
        LocalFree(active);
    }

    auto prio = reg::read_dword(HKEY_LOCAL_MACHINE, kPrioritySubkey, kPriorityVal);
    bool prio_ok = prio.has_value() && (*prio == 0x26);

    if (plan_active && prio_ok) {
        detail_out = L"FuckWindowsBai Power Plan active, Win32PrioritySeparation = 0x26";
        return TweakState::Applied;
    }
    if (plan_active || prio_ok) {
        detail_out = L"Partially configured";
        return TweakState::Partial;
    }
    detail_out = L"Stock Windows power plan and scheduler quanta";
    return TweakState::Default;
}

TweakResult PowerPlanTweak::apply(SnapshotManager& snap) {
    GUID* active = nullptr;
    if (PowerGetActiveScheme(nullptr, &active) == ERROR_SUCCESS && active) {
        if (!IsEqualGUID(*active, kCustomSchemeGuid)) {
            snap.record_power_scheme(guid_to_str(*active));
        }
        LocalFree(active);
    }
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kPrioritySubkey, kPriorityVal);

    GUID target = kCustomSchemeGuid;
    DWORD name_sz = 0;
    if (PowerReadFriendlyName(nullptr, &target, nullptr, nullptr, nullptr, &name_sz) != ERROR_SUCCESS) {
        GUID* dst = &target;
        DWORD rc = PowerDuplicateScheme(nullptr, &kHighPerfGuid, &dst);
        if (rc != ERROR_SUCCESS && rc != ERROR_ALREADY_EXISTS) {
            rc = PowerDuplicateScheme(nullptr, &kBalancedGuid, &dst);
        }
        if (dst && dst != &target) {
            target = *dst;
            LocalFree(dst);
        }
        if (rc != ERROR_SUCCESS && rc != ERROR_ALREADY_EXISTS) {
            return {false, false, L"PowerDuplicateScheme failed: " + reg::format_win32_error(rc)};
        }
    }

    wchar_t friendly[] = L"FuckWindowsBai Vanguard-Safe Gaming";
    PowerWriteFriendlyName(nullptr, &target, nullptr, nullptr,
        reinterpret_cast<UCHAR*>(friendly),
        static_cast<DWORD>(sizeof(friendly)));

    PowerWriteACValueIndex(nullptr, &target, &kSubProc, &kCoreParkMin, 100);
    PowerWriteACValueIndex(nullptr, &target, &kSubProc, &kProcMinState, 10);
    PowerWriteACValueIndex(nullptr, &target, &kSubProc, &kProcMaxState, 100);
    PowerWriteACValueIndex(nullptr, &target, &kSubPcie, &kPcieAspm, 0);
    PowerWriteACValueIndex(nullptr, &target, &kSubUsb, &kUsbSuspend, 0);

    DWORD rc = PowerSetActiveScheme(nullptr, &target);
    if (rc != ERROR_SUCCESS) {
        return {false, false, L"PowerSetActiveScheme failed: " + reg::format_win32_error(rc)};
    }
    set_win11_power_overlay(true);

    LONG rrc = reg::write_dword(HKEY_LOCAL_MACHINE, kPrioritySubkey, kPriorityVal, 0x26);
    if (rrc != ERROR_SUCCESS) {
        return {false, false, L"Win32PrioritySeparation write failed: " + reg::format_win32_error(rrc)};
    }

    return {true, false, L"Custom power plan activated and Win32PrioritySeparation set to 0x26"};
}

TweakResult PowerPlanTweak::revert(SnapshotManager& snap) {
    GUID restore = kBalancedGuid;
    if (auto orig = snap.original_power_scheme(); orig.has_value()) {
        str_to_guid(*orig, restore);
    }
    DWORD rc = PowerSetActiveScheme(nullptr, &restore);
    if (rc != ERROR_SUCCESS && !IsEqualGUID(restore, kBalancedGuid)) {
        rc = PowerSetActiveScheme(nullptr, &kBalancedGuid);
    }
    PowerDeleteScheme(nullptr, &kCustomSchemeGuid);
    set_win11_power_overlay(false);

    DWORD orig_prio = 0x02;
    if (auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, kPrioritySubkey, kPriorityVal); rec && rec->existed) {
        orig_prio = rec->dword_val;
    }
    reg::write_dword(HKEY_LOCAL_MACHINE, kPrioritySubkey, kPriorityVal, orig_prio);

    if (rc != ERROR_SUCCESS) {
        return {false, false, L"PowerSetActiveScheme restore failed: " + reg::format_win32_error(rc)};
    }
    return {true, false, L"Original power plan and Win32PrioritySeparation restored"};
}

} // namespace maxopt
