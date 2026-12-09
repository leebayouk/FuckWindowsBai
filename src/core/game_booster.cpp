#include "core/game_booster.hpp"
#include "core/privilege.hpp"
#include "core/pure_logic.hpp"
#include "core/win_raii.hpp"

#include <tlhelp32.h>
#include <chrono>

namespace maxopt {

namespace {
using FnNtSetSystemInformation = LONG(NTAPI*)(ULONG, PVOID, ULONG);
constexpr ULONG kSystemMemoryListInformation = 80;
constexpr ULONG kMemoryPurgeStandbyList = 4;
constexpr unsigned long long kAutoPurgeThresholdMb = 2048ULL;
} // namespace

GameBooster::GameBooster(std::function<void(const std::wstring&)> on_log)
    : on_log_(std::move(on_log)) {
    thread_ = std::thread([this] { loop(); });
}

GameBooster::~GameBooster() {
    stop_.store(true);
    if (thread_.joinable()) thread_.join();
    restore_game_priority();
    restore_background_apps();
}

void GameBooster::set_booster_enabled(bool enabled) {
    booster_enabled_.store(enabled);
    if (!enabled) {
        restore_game_priority();
        restore_background_apps();
        std::lock_guard lock(mtx_);
        active_game_.clear();
        active_profile_summary_.clear();
    }
}

void GameBooster::set_auto_purge_enabled(bool enabled) {
    auto_purge_enabled_.store(enabled);
}

std::wstring GameBooster::active_game() const {
    std::lock_guard lock(mtx_);
    return active_game_;
}

std::wstring GameBooster::active_profile_status() const {
    std::lock_guard lock(mtx_);
    if (!active_game_.empty()) {
        return L"Active: " + active_game_ + L" (" + active_profile_summary_ + L")";
    }
    return booster_enabled_.load()
        ? L"Watching 10 per-game auto-profiles (VALORANT, CS2, GD, Apex, Fortnite...)"
        : L"Per-game auto-profiles idle (enable Game Booster to watch)";
}

bool GameBooster::purge_standby_now(long long& freed_mb_out) {
    freed_mb_out = 0;
    enable_privilege(SE_PROF_SINGLE_PROCESS_NAME);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) return false;
    auto fn = reinterpret_cast<FnNtSetSystemInformation>(GetProcAddress(ntdll, "NtSetSystemInformation"));
    if (!fn) return false;

    MEMORYSTATUSEX before{sizeof(before)};
    GlobalMemoryStatusEx(&before);
    ULONG cmd = kMemoryPurgeStandbyList;
    if (fn(kSystemMemoryListInformation, &cmd, sizeof(cmd)) < 0) return false;

    MEMORYSTATUSEX after{sizeof(after)};
    GlobalMemoryStatusEx(&after);
    long long delta = static_cast<long long>(after.ullAvailPhys / (1024ULL * 1024ULL)) -
                      static_cast<long long>(before.ullAvailPhys / (1024ULL * 1024ULL));
    freed_mb_out = (delta > 0) ? delta : 0;
    return true;
}

void GameBooster::apply_game_priority(DWORD pid) {
    if (pid == 0) return;
    UniqueHandle proc(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_SET_INFORMATION, FALSE, pid));
    if (!proc) return;
    DWORD orig = GetPriorityClass(proc.h);
    if (orig != 0 && orig != HIGH_PRIORITY_CLASS && orig != REALTIME_PRIORITY_CLASS) {
        if (SetPriorityClass(proc.h, HIGH_PRIORITY_CLASS)) {
            std::lock_guard lock(mtx_);
            active_game_pid_ = pid;
            saved_game_priority_ = orig;
        }
    }
}

void GameBooster::restore_game_priority() {
    DWORD pid = 0;
    DWORD orig = 0;
    {
        std::lock_guard lock(mtx_);
        pid = active_game_pid_;
        orig = saved_game_priority_;
        active_game_pid_ = 0;
        saved_game_priority_ = 0;
    }
    if (pid != 0 && orig != 0) {
        UniqueHandle proc(OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid));
        if (proc) SetPriorityClass(proc.h, orig);
    }
}

void GameBooster::throttle_background_apps() {
    UniqueHandle snap(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (!snap) return;
    PROCESSENTRY32W pe{sizeof(pe)};
    if (!Process32FirstW(snap.h, &pe)) return;

    std::lock_guard lock(mtx_);
    do {
        if (!logic::is_throttlable_bg_exe(pe.szExeFile)) continue;
        if (saved_priorities_.count(pe.th32ProcessID)) continue;
        UniqueHandle proc(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_SET_INFORMATION, FALSE, pe.th32ProcessID));
        if (!proc) continue;
        DWORD orig = GetPriorityClass(proc.h);
        if (orig != 0 && orig != IDLE_PRIORITY_CLASS && orig != BELOW_NORMAL_PRIORITY_CLASS) {
            if (SetPriorityClass(proc.h, BELOW_NORMAL_PRIORITY_CLASS)) {
                saved_priorities_[pe.th32ProcessID] = orig;
            }
        }
    } while (Process32NextW(snap.h, &pe));
}

void GameBooster::restore_background_apps() {
    std::lock_guard lock(mtx_);
    for (const auto& [pid, orig] : saved_priorities_) {
        UniqueHandle proc(OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid));
        if (proc) SetPriorityClass(proc.h, orig);
    }
    saved_priorities_.clear();
}

void GameBooster::loop() {
    auto last_auto_purge = std::chrono::steady_clock::now() - std::chrono::seconds(120);
    bool was_boosting = false;

    while (!stop_.load()) {
        for (int i = 0; i < 20 && !stop_.load(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
        }
        if (stop_.load()) break;

        if (booster_enabled_.load()) {
            std::optional<logic::GameAutoProfile> matched;
            DWORD found_pid = 0;
            UniqueHandle snap(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
            if (snap) {
                PROCESSENTRY32W pe{sizeof(pe)};
                if (Process32FirstW(snap.h, &pe)) {
                    do {
                        auto prof = logic::lookup_game_auto_profile(pe.szExeFile);
                        if (prof.has_value()) {
                            matched = prof;
                            found_pid = pe.th32ProcessID;
                            break;
                        }
                    } while (Process32NextW(snap.h, &pe));
                }
            }

            if (matched.has_value() && !was_boosting) {
                was_boosting = true;
                {
                    std::lock_guard lock(mtx_);
                    active_game_ = std::wstring(matched->display_name);
                    active_profile_summary_ = std::wstring(matched->summary);
                }
                long long freed = 0;
                if (matched->purge_standby) purge_standby_now(freed);
                if (matched->throttle_bg) throttle_background_apps();
                if (matched->high_priority) apply_game_priority(found_pid);
                if (on_log_) {
                    on_log_(L"Auto-Profile active for " + std::wstring(matched->display_name) +
                            L" (" + std::wstring(matched->summary) + L", +" + std::to_wstring(freed) + L" MB purged)");
                }
            } else if (!matched.has_value() && was_boosting) {
                was_boosting = false;
                restore_game_priority();
                restore_background_apps();
                {
                    std::lock_guard lock(mtx_);
                    active_game_.clear();
                    active_profile_summary_.clear();
                }
                if (on_log_) on_log_(L"Game exited: restored game & background app priorities");
            }
        } else if (was_boosting) {
            was_boosting = false;
            restore_game_priority();
            restore_background_apps();
        }

        if (auto_purge_enabled_.load()) {
            auto now = std::chrono::steady_clock::now();
            if (now - last_auto_purge >= std::chrono::seconds(60)) {
                MEMORYSTATUSEX ms{sizeof(ms)};
                if (GlobalMemoryStatusEx(&ms)) {
                    unsigned long long avail_mb = ms.ullAvailPhys / (1024ULL * 1024ULL);
                    if (avail_mb < kAutoPurgeThresholdMb) {
                        long long freed = 0;
                        if (purge_standby_now(freed)) {
                            last_auto_purge = now;
                            if (on_log_) {
                                on_log_(L"Auto-Purge triggered (<2 GB free): reclaimed +" + std::to_wstring(freed) + L" MB");
                            }
                        }
                    }
                }
            }
        }
    }
}

} // namespace maxopt
