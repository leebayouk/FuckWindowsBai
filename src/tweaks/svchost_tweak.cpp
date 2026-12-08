#include "tweaks/svchost_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
constexpr wchar_t kCtrlSubkey[] = L"SYSTEM\\CurrentControlSet\\Control";
constexpr wchar_t kSplitVal[]   = L"SvcHostSplitThresholdInKB";
constexpr DWORD kMinThresholdKb = 0x04000000; // 64 GB in KB (67,108,864 KB)

DWORD compute_target_threshold_kb() {
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        unsigned long long kb = (ms.ullTotalPhys / 1024ULL) + (1024ULL * 1024ULL);
        if (kb > 0xFFFFFFFFULL) kb = 0xFFFFFFFFULL;
        if (kb > kMinThresholdKb) return static_cast<DWORD>(kb);
    }
    return kMinThresholdKb;
}
} // namespace

TweakState SvchostConsolidationTweak::inspect(std::wstring& detail_out) {
    auto cur = reg::read_dword(HKEY_LOCAL_MACHINE, kCtrlSubkey, kSplitVal);
    DWORD target = compute_target_threshold_kb();
    if (cur && *cur >= target) {
        detail_out = L"Consolidated (threshold = " + std::to_wstring(*cur / 1024) + L" MB)";
        return TweakState::Applied;
    }
    if (cur) {
        detail_out = L"Default split mode (" + std::to_wstring(*cur / 1024) + L" MB threshold)";
    } else {
        detail_out = L"Default Windows per-service svchost splitting";
    }
    return TweakState::Default;
}

TweakResult SvchostConsolidationTweak::apply(SnapshotManager& snap) {
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kCtrlSubkey, kSplitVal);
    DWORD target = compute_target_threshold_kb();
    LONG rc = reg::write_dword(HKEY_LOCAL_MACHINE, kCtrlSubkey, kSplitVal, target);
    if (rc != ERROR_SUCCESS) {
        return {false, false, L"SvcHostSplitThresholdInKB write failed: " + reg::format_win32_error(rc)};
    }
    return {true, true, L"Svchost consolidation enabled (reboot to drop ~30-50 svchost processes)"};
}

TweakResult SvchostConsolidationTweak::revert(SnapshotManager& snap) {
    auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, kCtrlSubkey, kSplitVal);
    DWORD fallback = 3670016; // Stock Windows 3.5 GB threshold in KB
    if (rec && rec->existed) {
        reg::write_dword(HKEY_LOCAL_MACHINE, kCtrlSubkey, kSplitVal, rec->dword_val);
    } else {
        reg::write_dword(HKEY_LOCAL_MACHINE, kCtrlSubkey, kSplitVal, fallback);
    }
    return {true, true, L"Restored default Windows svchost split threshold (reboot required)"};
}

} // namespace maxopt
