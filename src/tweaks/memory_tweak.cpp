#include "tweaks/memory_tweak.hpp"
#include "core/privilege.hpp"

#include <windows.h>
#include <cstdio>

namespace maxopt {

namespace {
using FnNtSetSystemInformation = LONG(NTAPI*)(ULONG, PVOID, ULONG);
constexpr ULONG kSystemMemoryListInformation = 80;
constexpr ULONG kMemoryPurgeStandbyList = 4;
} // namespace

TweakState StandbyPurgeTweak::inspect(std::wstring& detail_out) {
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        unsigned long long avail_mb = ms.ullAvailPhys / (1024ULL * 1024ULL);
        unsigned long long total_mb = ms.ullTotalPhys / (1024ULL * 1024ULL);
        detail_out = L"RAM load: " + std::to_wstring(ms.dwMemoryLoad) + L"% (" +
                     std::to_wstring(avail_mb) + L" / " + std::to_wstring(total_mb) + L" MB available)";
    } else {
        detail_out = L"Ready to purge standby list";
    }
    return TweakState::Default;
}

TweakResult StandbyPurgeTweak::apply(SnapshotManager&) {
    enable_privilege(SE_PROF_SINGLE_PROCESS_NAME);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) return {false, false, L"ntdll.dll handle unavailable"};

    auto fn = reinterpret_cast<FnNtSetSystemInformation>(GetProcAddress(ntdll, "NtSetSystemInformation"));
    if (!fn) return {false, false, L"NtSetSystemInformation export not found"};

    MEMORYSTATUSEX before{};
    before.dwLength = sizeof(before);
    GlobalMemoryStatusEx(&before);

    ULONG cmd = kMemoryPurgeStandbyList;
    LONG status = fn(kSystemMemoryListInformation, &cmd, sizeof(cmd));
    if (status < 0) {
        wchar_t hex[32]{};
        swprintf_s(hex, L"0x%08X", static_cast<unsigned int>(status));
        return {false, false, std::wstring(L"NtSetSystemInformation failed: NTSTATUS ") + hex};
    }

    MEMORYSTATUSEX after{};
    after.dwLength = sizeof(after);
    GlobalMemoryStatusEx(&after);

    long long freed_mb = static_cast<long long>(after.ullAvailPhys / (1024ULL * 1024ULL)) -
                         static_cast<long long>(before.ullAvailPhys / (1024ULL * 1024ULL));
    return {true, false, L"Standby list purged (" + std::to_wstring(freed_mb > 0 ? freed_mb : 0) + L" MB delta)"};
}

TweakResult StandbyPurgeTweak::revert(SnapshotManager&) {
    return {true, false, L"Standby cache repopulates automatically as Windows runs"};
}

} // namespace maxopt
