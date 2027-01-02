#include "tweaks/kernel_io_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
struct KernelRule {
    const wchar_t* subkey;
    const wchar_t* value;
    DWORD target;
};

const KernelRule kKernelRules[] = {
    {L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management", L"DisablePagingExecutive", 1},
    {L"SYSTEM\\CurrentControlSet\\Control\\FileSystem", L"NtfsDisableLastAccessUpdate", 1}
};
} // namespace

TweakState KernelIoTweak::inspect(std::wstring& detail_out) {
    size_t hits = 0;
    constexpr size_t total = sizeof(kKernelRules) / sizeof(kKernelRules[0]);
    for (const auto& r : kKernelRules) {
        auto v = reg::read_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value);
        if (v && *v == r.target) ++hits;
    }
    detail_out = std::to_wstring(hits) + L"/" + std::to_wstring(total) + L" kernel/I/O settings tuned";
    if (hits == total) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult KernelIoTweak::apply(SnapshotManager& snap) {
    size_t ok = 0;
    for (const auto& r : kKernelRules) {
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value);
        if (reg::write_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value, r.target) == ERROR_SUCCESS) ++ok;
    }
    return {ok > 0, true, L"Applied " + std::to_wstring(ok) + L"/2 kernel memory & NTFS I/O tweaks (EcoQoS preserved; reboot required)"};
}

TweakResult KernelIoTweak::revert(SnapshotManager& snap) {
    size_t restored = 0;
    for (const auto& r : kKernelRules) {
        auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, r.subkey, r.value);
        if (rec && rec->existed) {
            reg::write_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value, rec->dword_val);
        } else {
            reg::delete_value(HKEY_LOCAL_MACHINE, r.subkey, r.value);
        }
        ++restored;
    }
    // Clean up legacy PowerThrottlingOff if set by an older build
    constexpr wchar_t kPtKey[] = L"SYSTEM\\CurrentControlSet\\Control\\Power\\PowerThrottling";
    if (auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, kPtKey, L"PowerThrottlingOff"); rec && rec->existed) {
        reg::write_dword(HKEY_LOCAL_MACHINE, kPtKey, L"PowerThrottlingOff", rec->dword_val);
    } else {
        reg::delete_value(HKEY_LOCAL_MACHINE, kPtKey, L"PowerThrottlingOff");
    }
    return {true, true, L"Reverted " + std::to_wstring(restored) + L" kernel/I/O settings"};
}

} // namespace maxopt
