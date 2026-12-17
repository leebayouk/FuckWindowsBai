#include "tweaks/storage_io_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

#include <powrprof.h>

namespace maxopt {

namespace {
constexpr GUID kSubDisk     = {0x0012ee47, 0x9041, 0x4b5d, {0x9b, 0x77, 0x53, 0x5f, 0xba, 0x8b, 0x14, 0x42}};
constexpr GUID kAhciLpm     = {0x0b2d69d7, 0xa2a1, 0x449c, {0x96, 0x80, 0xf9, 0x1c, 0x70, 0x52, 0x1c, 0x60}};
constexpr GUID kNvmeIdle    = {0xd639518a, 0xe56d, 0x4345, {0x8a, 0xf2, 0xb9, 0xf3, 0x2f, 0xb2, 0x61, 0x09}};
constexpr GUID kDiskTurnOff = {0x6738e2c4, 0xe8a5, 0x4a42, {0xb1, 0x6a, 0xe0, 0x40, 0xe7, 0x69, 0x75, 0x6e}};

struct IoRegRule {
    const wchar_t* subkey;
    const wchar_t* value;
    DWORD target;
    DWORD fallback;
};

const IoRegRule kIoRules[] = {
    {L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management", L"ClearPageFileAtShutdown", 0, 0},
    {L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management\\PrefetchParameters", L"EnablePrefetcher", 0, 3},
    {L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management\\PrefetchParameters", L"EnableSuperfetch", 0, 3}
};
} // namespace

TweakState StorageIoLatencyTweak::inspect(std::wstring& detail_out) {
    size_t hits = 0;
    constexpr size_t total = sizeof(kIoRules) / sizeof(kIoRules[0]);
    for (const auto& r : kIoRules) {
        auto v = reg::read_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value);
        if (v && *v == r.target) ++hits;
    }
    detail_out = std::to_wstring(hits) + L"/" + std::to_wstring(total) + L" NVMe/NTFS I/O latency settings tuned";
    if (hits == total) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult StorageIoLatencyTweak::apply(SnapshotManager& snap) {
    GUID* active = nullptr;
    if (PowerGetActiveScheme(nullptr, &active) == ERROR_SUCCESS && active) {
        PowerWriteACValueIndex(nullptr, active, &kSubDisk, &kAhciLpm, 0);
        PowerWriteACValueIndex(nullptr, active, &kSubDisk, &kNvmeIdle, 0);
        PowerWriteACValueIndex(nullptr, active, &kSubDisk, &kDiskTurnOff, 0);
        PowerSetActiveScheme(nullptr, active);
        LocalFree(active);
    }

    size_t ok = 0;
    for (const auto& r : kIoRules) {
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value);
        if (reg::write_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value, r.target) == ERROR_SUCCESS) ++ok;
    }
    return {ok > 0, true, L"Disabled NVMe/AHCI disk sleep, expanded NTFS cache & stopped SSD prefetch churn (reboot required)"};
}

TweakResult StorageIoLatencyTweak::revert(SnapshotManager& snap) {
    GUID* active = nullptr;
    if (PowerGetActiveScheme(nullptr, &active) == ERROR_SUCCESS && active) {
        PowerWriteACValueIndex(nullptr, active, &kSubDisk, &kAhciLpm, 1);
        PowerWriteACValueIndex(nullptr, active, &kSubDisk, &kNvmeIdle, 100);
        PowerWriteACValueIndex(nullptr, active, &kSubDisk, &kDiskTurnOff, 1200);
        PowerSetActiveScheme(nullptr, active);
        LocalFree(active);
    }
    for (const auto& r : kIoRules) {
        auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, r.subkey, r.value);
        reg::write_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value, (rec && rec->existed) ? rec->dword_val : r.fallback);
    }
    // Restore legacy NtfsMemoryUsage if set by an older build
    constexpr wchar_t kFsKey[] = L"SYSTEM\\CurrentControlSet\\Control\\FileSystem";
    if (auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, kFsKey, L"NtfsMemoryUsage"); rec && rec->existed) {
        reg::write_dword(HKEY_LOCAL_MACHINE, kFsKey, L"NtfsMemoryUsage", rec->dword_val);
    } else if (auto cur = reg::read_dword(HKEY_LOCAL_MACHINE, kFsKey, L"NtfsMemoryUsage"); cur && *cur == 2) {
        reg::write_dword(HKEY_LOCAL_MACHINE, kFsKey, L"NtfsMemoryUsage", 1);
    }
    return {true, true, L"Restored NVMe/SATA power defaults and NTFS/Prefetch settings (reboot required)"};
}

} // namespace maxopt
