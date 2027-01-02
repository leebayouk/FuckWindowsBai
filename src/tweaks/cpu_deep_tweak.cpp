#include "tweaks/cpu_deep_tweak.hpp"
#include "core/win_raii.hpp"

#include <powrprof.h>

namespace maxopt {

namespace {
constexpr GUID kSubProc       = {0x54533251, 0x82be, 0x4824, {0x96, 0xc1, 0x47, 0xb6, 0x0b, 0x74, 0x0d, 0x00}};
constexpr GUID kBoostMode     = {0xbe337238, 0x0d82, 0x4146, {0xa9, 0x60, 0x4f, 0x37, 0x49, 0xd4, 0x70, 0xc7}};
constexpr GUID kIncThresh     = {0x06cadf0e, 0x64ed, 0x448a, {0x89, 0x27, 0xce, 0x7b, 0xf9, 0x0e, 0xb3, 0x5d}};
constexpr GUID kDecThresh     = {0x12a0ab44, 0xfe28, 0x4fa9, {0xb3, 0xbd, 0x4b, 0x64, 0xf4, 0x49, 0x60, 0xa6}};
constexpr GUID kIncTime       = {0x984cf492, 0x3bed, 0x4488, {0xa8, 0xf9, 0x42, 0x86, 0xc9, 0x7b, 0xf5, 0xaa}};
constexpr GUID kCheckInterval = {0x4d2b0152, 0x7d5c, 0x498b, {0x88, 0xe2, 0x34, 0x34, 0x53, 0x92, 0xa2, 0xc5}};
constexpr GUID kParkOverutil  = {0x943c8cb6, 0x6f93, 0x4227, {0xad, 0x87, 0xe9, 0xa3, 0xfe, 0xec, 0x08, 0xd1}};
constexpr GUID kHeteroShort   = {0xbae08b81, 0x2d5e, 0x4688, {0xad, 0x6a, 0x13, 0x24, 0x33, 0x56, 0x65, 0x4b}};
} // namespace

TweakState CpuPowerDeepTweak::inspect(std::wstring& detail_out) {
    GUID* active = nullptr;
    if (PowerGetActiveScheme(nullptr, &active) != ERROR_SUCCESS || !active) {
        detail_out = L"Could not query active power plan";
        return TweakState::Default;
    }
    DWORD park = 0, inc = 0, interval = 0;
    int hits = 0;
    if (PowerReadACValueIndex(nullptr, active, &kSubProc, &kIncThresh, &inc) == ERROR_SUCCESS && inc <= 10) ++hits;
    if (PowerReadACValueIndex(nullptr, active, &kSubProc, &kCheckInterval, &interval) == ERROR_SUCCESS && interval <= 15) ++hits;
    if (PowerReadACValueIndex(nullptr, active, &kSubProc, &kParkOverutil, &park) == ERROR_SUCCESS && park >= 100) ++hits;
    LocalFree(active);

    detail_out = std::to_wstring(hits) + L"/3 CPU boost ramp & P-Core scheduler rules tuned";
    if (hits == 3) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult CpuPowerDeepTweak::apply(SnapshotManager&) {
    GUID* active = nullptr;
    if (PowerGetActiveScheme(nullptr, &active) != ERROR_SUCCESS || !active) {
        return {false, false, L"PowerGetActiveScheme failed"};
    }
    PowerWriteACValueIndex(nullptr, active, &kSubProc, &kBoostMode, 2);
    PowerWriteACValueIndex(nullptr, active, &kSubProc, &kIncThresh, 10);
    PowerWriteACValueIndex(nullptr, active, &kSubProc, &kDecThresh, 8);
    PowerWriteACValueIndex(nullptr, active, &kSubProc, &kIncTime, 1);
    PowerWriteACValueIndex(nullptr, active, &kSubProc, &kCheckInterval, 15);
    PowerWriteACValueIndex(nullptr, active, &kSubProc, &kParkOverutil, 100);
    PowerWriteACValueIndex(nullptr, active, &kSubProc, &kHeteroShort, 2);
    PowerSetActiveScheme(nullptr, active);
    LocalFree(active);
    return {true, false, L"Tuned CPU Aggressive Boost ramp (10% / 15ms) and P-Core thread preference"};
}

TweakResult CpuPowerDeepTweak::revert(SnapshotManager&) {
    GUID* active = nullptr;
    if (PowerGetActiveScheme(nullptr, &active) != ERROR_SUCCESS || !active) {
        return {false, false, L"PowerGetActiveScheme failed"};
    }
    PowerWriteACValueIndex(nullptr, active, &kSubProc, &kBoostMode, 2);
    PowerWriteACValueIndex(nullptr, active, &kSubProc, &kIncThresh, 30);
    PowerWriteACValueIndex(nullptr, active, &kSubProc, &kDecThresh, 10);
    PowerWriteACValueIndex(nullptr, active, &kSubProc, &kIncTime, 1);
    PowerWriteACValueIndex(nullptr, active, &kSubProc, &kCheckInterval, 30);
    PowerWriteACValueIndex(nullptr, active, &kSubProc, &kParkOverutil, 60);
    PowerWriteACValueIndex(nullptr, active, &kSubProc, &kHeteroShort, 5);
    PowerSetActiveScheme(nullptr, active);
    LocalFree(active);
    return {true, false, L"Restored default Windows CPU boost thresholds and scheduler policy"};
}

} // namespace maxopt
