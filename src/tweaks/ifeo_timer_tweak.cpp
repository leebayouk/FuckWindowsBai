#include "tweaks/ifeo_timer_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
struct TimerRule {
    const wchar_t* subkey;
    const wchar_t* value;
    DWORD target;
};

const TimerRule kTimerRules[] = {
    {L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\kernel", L"GlobalTimerResolutionRequests", 1},
    {L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Power", L"CoalescingTimerInterval", 0}
};

constexpr const wchar_t* kGameExes[] = {
    L"VALORANT-Win64-Shipping.exe",
    L"TslGame.exe",
    L"cs2.exe",
    L"GeometryDash.exe",
    L"FortniteClient-Win64-Shipping.exe",
    L"r5apex.exe",
    L"Overwatch.exe",
    L"dota2.exe",
    L"cod.exe",
    L"RainbowSix.exe"
};

std::wstring ifeo_perf_subkey(const wchar_t* exe) {
    return std::wstring(L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\") +
           exe + L"\\PerfOptions";
}
} // namespace

TweakState TimerLatencyTweak::inspect(std::wstring& detail_out) {
    size_t hits = 0;
    constexpr size_t total = sizeof(kTimerRules) / sizeof(kTimerRules[0]);
    for (const auto& r : kTimerRules) {
        auto v = reg::read_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value);
        if (v && *v == r.target) ++hits;
    }
    detail_out = std::to_wstring(hits) + L"/" + std::to_wstring(total) + L" kernel timer latency flags set";
    if (hits == total) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult TimerLatencyTweak::apply(SnapshotManager& snap) {
    size_t ok = 0;
    for (const auto& r : kTimerRules) {
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value);
        if (reg::write_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value, r.target) == ERROR_SUCCESS) ++ok;
    }
    return {ok > 0, true, L"Applied " + std::to_wstring(ok) + L"/2 kernel timer resolution tweaks (reboot required)"};
}

TweakResult TimerLatencyTweak::revert(SnapshotManager& snap) {
    for (const auto& r : kTimerRules) {
        auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, r.subkey, r.value);
        if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value, rec->dword_val);
        else reg::delete_value(HKEY_LOCAL_MACHINE, r.subkey, r.value);
    }
    // Clean up legacy SerializeTimerExpiration if set by an older build
    constexpr wchar_t kKernelKey[] = L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\kernel";
    if (auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, kKernelKey, L"SerializeTimerExpiration"); rec && rec->existed) {
        reg::write_dword(HKEY_LOCAL_MACHINE, kKernelKey, L"SerializeTimerExpiration", rec->dword_val);
    } else {
        reg::delete_value(HKEY_LOCAL_MACHINE, kKernelKey, L"SerializeTimerExpiration");
    }
    return {true, true, L"Reverted kernel timer resolution settings"};
}

TweakState GamePriorityIfeoTweak::inspect(std::wstring& detail_out) {
    size_t hits = 0;
    constexpr size_t total = sizeof(kGameExes) / sizeof(kGameExes[0]);
    for (const wchar_t* exe : kGameExes) {
        auto sub = ifeo_perf_subkey(exe);
        auto v = reg::read_dword(HKEY_LOCAL_MACHINE, sub.c_str(), L"CpuPriorityClass");
        if (v && *v == 3) ++hits;
    }
    detail_out = std::to_wstring(hits) + L"/" + std::to_wstring(total) + L" game executables set to High CPU priority";
    if (hits == total) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult GamePriorityIfeoTweak::apply(SnapshotManager& snap) {
    size_t ok = 0;
    for (const wchar_t* exe : kGameExes) {
        auto sub = ifeo_perf_subkey(exe);
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, sub.c_str(), L"CpuPriorityClass");
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, sub.c_str(), L"IoPriority");
        if (reg::write_dword(HKEY_LOCAL_MACHINE, sub.c_str(), L"CpuPriorityClass", 3) == ERROR_SUCCESS) {
            reg::write_dword(HKEY_LOCAL_MACHINE, sub.c_str(), L"IoPriority", 3);
            ++ok;
        }
    }
    return {ok > 0, false, L"Set High CPU & I/O priority (IFEO) for " + std::to_wstring(ok) + L" competitive game(s) including PUBG"};
}

TweakResult GamePriorityIfeoTweak::revert(SnapshotManager& snap) {
    for (const wchar_t* exe : kGameExes) {
        auto sub = ifeo_perf_subkey(exe);
        for (const wchar_t* val : {L"CpuPriorityClass", L"IoPriority"}) {
            auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, sub.c_str(), val);
            if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, sub.c_str(), val, rec->dword_val);
            else reg::delete_value(HKEY_LOCAL_MACHINE, sub.c_str(), val);
        }
    }
    return {true, false, L"Removed custom IFEO CPU & I/O priority overrides"};
}

} // namespace maxopt
