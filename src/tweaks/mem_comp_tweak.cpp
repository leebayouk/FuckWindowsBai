#include "tweaks/mem_comp_tweak.hpp"
#include "core/pure_logic.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
constexpr wchar_t kMmKey[] = L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management";
constexpr wchar_t kStateKey[] = L"SOFTWARE\\FuckWindowsBai";
constexpr wchar_t kStateVal[] = L"MemCompDisabled";

bool run_ps(const std::wstring& cmd) { return proc::run_hidden_ps(cmd, 20000); }

unsigned long long installed_ram_mb() {
    MEMORYSTATUSEX ms{sizeof(ms)};
    if (GlobalMemoryStatusEx(&ms)) return ms.ullTotalPhys / (1024ULL * 1024ULL);
    return 0;
}
} // namespace

TweakState MemoryCompressionTweak::inspect(std::wstring& detail_out) {
    unsigned long long ram = installed_ram_mb();
    auto flag = reg::read_dword(HKEY_LOCAL_MACHINE, kStateKey, kStateVal);
    if (flag && *flag == 1) {
        detail_out = L"Memory Compression disabled (" + std::to_wstring(ram) + L" MB RAM)";
        return TweakState::Applied;
    }
    detail_out = L"Windows Memory Compression active (" + std::to_wstring(ram) + L" MB RAM detected)";
    return TweakState::Default;
}

TweakResult MemoryCompressionTweak::apply(SnapshotManager& snap) {
    unsigned long long ram = installed_ram_mb();
    if (!logic::is_ram_safe_for_no_compression(ram)) {
        return {false, false, L"Blocked for safety: detected " + std::to_wstring(ram) + L" MB RAM (requires >= 24 GB)"};
    }

    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kMmKey, L"LargeSystemCache");
    reg::write_dword(HKEY_LOCAL_MACHINE, kMmKey, L"LargeSystemCache", 0);
    bool ok = run_ps(L"Disable-MMAgent -MemoryCompression -ErrorAction Stop");
    if (!ok) {
        return {false, false, L"Disable-MMAgent failed or timed out; Memory Compression left unchanged"};
    }
    reg::write_dword(HKEY_LOCAL_MACHINE, kStateKey, kStateVal, 1);
    return {true, true, L"Disabled Memory Compression and set LargeSystemCache=0 (reboot required)"};
}

TweakResult MemoryCompressionTweak::revert(SnapshotManager& snap) {
    if (auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, kMmKey, L"LargeSystemCache"); rec && rec->existed) {
        reg::write_dword(HKEY_LOCAL_MACHINE, kMmKey, L"LargeSystemCache", rec->dword_val);
    }
    run_ps(L"Enable-MMAgent -MemoryCompression -ErrorAction SilentlyContinue");
    reg::delete_value(HKEY_LOCAL_MACHINE, kStateKey, kStateVal);
    return {true, true, L"Re-enabled Windows Memory Compression (reboot required)"};
}

} // namespace maxopt
