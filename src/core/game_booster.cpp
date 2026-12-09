#include "core/game_booster.hpp"
#include "core/privilege.hpp"
#include "core/win_raii.hpp"

#include <shlobj.h>
#include <tlhelp32.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace maxopt {

namespace {
using FnNtSetSystemInformation = LONG(NTAPI*)(ULONG, PVOID, ULONG);
constexpr ULONG kSystemMemoryListInformation = 80;
constexpr ULONG kMemoryPurgeStandbyList = 4;
constexpr unsigned long long kAutoPurgeThresholdMb = 2048ULL;
constexpr DWORD kIdleMaintThresholdMs = 5UL * 60UL * 1000UL; // 5 minutes idle

size_t clean_stale_user_temp_files() {
    wchar_t tmp[MAX_PATH]{};
    if (GetTempPathW(MAX_PATH, tmp) == 0) return 0;
    std::error_code ec;
    size_t removed = 0;
    auto cutoff = std::filesystem::file_time_type::clock::now() - std::chrono::hours(1);
    for (const auto& entry : std::filesystem::directory_iterator(tmp, std::filesystem::directory_options::skip_permission_denied, ec)) {
        std::error_code fec;
        if (!entry.is_regular_file(fec)) continue;
        auto lwt = entry.last_write_time(fec);
        if (!fec && lwt < cutoff && std::filesystem::remove(entry.path(), fec)) {
            ++removed;
        }
    }
    return removed;
}

std::filesystem::path custom_profiles_path() {
    wchar_t* prog_data = nullptr;
    std::filesystem::path base;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_ProgramData, 0, nullptr, &prog_data)) && prog_data) {
        base = std::filesystem::path(prog_data) / L"FuckWindowsBai";
        CoTaskMemFree(prog_data);
    } else {
        base = std::filesystem::current_path();
    }
    std::error_code ec;
    std::filesystem::create_directories(base, ec);
    return base / L"game_profiles.json";
}

struct ActiveMatch {
    std::wstring display_name;
    std::wstring summary;
    bool high_priority = false;
    bool purge_standby = true;
    bool throttle_bg = true;
    DWORD pid = 0;
};
} // namespace

GameBooster::GameBooster(std::function<void(const std::wstring&)> on_log)
    : on_log_(std::move(on_log)) {
    load_custom_profiles();
    thread_ = std::thread([this] { loop(); });
}

GameBooster::~GameBooster() {
    stop_.store(true);
    if (thread_.joinable()) thread_.join();
    restore_game_priority();
    restore_background_apps();
}

void GameBooster::load_custom_profiles() {
    std::ifstream in(custom_profiles_path(), std::ios::binary);
    if (!in) return;
    std::ostringstream ss;
    ss << in.rdbuf();
    auto parsed = logic::parse_custom_game_profiles_json(ss.str());
    std::lock_guard lock(mtx_);
    custom_profiles_ = std::move(parsed);
}

void GameBooster::save_custom_profiles_locked() const {
    std::ofstream out(custom_profiles_path(), std::ios::binary | std::ios::trunc);
    if (!out) return;
    out << logic::serialize_custom_game_profiles_json(custom_profiles_);
}

std::vector<logic::CustomGameProfile> GameBooster::custom_profiles() const {
    std::lock_guard lock(mtx_);
    return custom_profiles_;
}

bool GameBooster::add_custom_profile(const logic::CustomGameProfile& prof, std::wstring& msg_out) {
    std::wstring norm = logic::normalize_game_exe_name(prof.exe_name);
    if (norm.empty()) {
        msg_out = L"Invalid executable name (enter e.g. eldenring.exe)";
        return false;
    }
    logic::CustomGameProfile entry = prof;
    entry.exe_name = norm;

    std::lock_guard lock(mtx_);
    for (auto& existing : custom_profiles_) {
        if (logic::iequals_wide(existing.exe_name, norm)) {
            existing = entry;
            save_custom_profiles_locked();
            msg_out = L"Updated custom profile for " + norm;
            return true;
        }
    }
    custom_profiles_.push_back(entry);
    save_custom_profiles_locked();
    msg_out = L"Added custom profile for " + norm;
    return true;
}

bool GameBooster::remove_custom_profile(size_t index, std::wstring& msg_out) {
    std::lock_guard lock(mtx_);
    if (index >= custom_profiles_.size()) {
        msg_out = L"Custom profile index out of range";
        return false;
    }
    std::wstring name = custom_profiles_[index].exe_name;
    custom_profiles_.erase(custom_profiles_.begin() + static_cast<ptrdiff_t>(index));
    save_custom_profiles_locked();
    msg_out = L"Removed custom profile for " + name;
    return true;
}

bool GameBooster::toggle_custom_profile_flag(size_t index, int flag_kind, std::wstring& msg_out) {
    std::lock_guard lock(mtx_);
    if (index >= custom_profiles_.size()) {
        msg_out = L"Custom profile index out of range";
        return false;
    }
    auto& p = custom_profiles_[index];
    if (flag_kind == 0) p.high_priority = !p.high_priority;
    else if (flag_kind == 1) p.purge_standby = !p.purge_standby;
    else if (flag_kind == 2) p.throttle_bg = !p.throttle_bg;
    else return false;
    save_custom_profiles_locked();
    msg_out = L"Updated " + p.exe_name + L": " +
              logic::format_custom_profile_summary(p.high_priority, p.purge_standby, p.throttle_bg);
    return true;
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

void GameBooster::set_idle_maint_enabled(bool enabled) {
    idle_maint_enabled_.store(enabled);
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
    size_t total = 10 + custom_profiles_.size();
    return booster_enabled_.load()
        ? (L"Watching " + std::to_wstring(total) + L" game profiles (" +
           std::to_wstring(custom_profiles_.size()) + L" custom + 10 built-in)")
        : (L"Per-game auto-profiles idle (" + std::to_wstring(custom_profiles_.size()) + L" custom + 10 built-in)");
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
    auto last_idle_maint = std::chrono::steady_clock::now() - std::chrono::minutes(20);
    bool was_boosting = false;

    while (!stop_.load()) {
        for (int i = 0; i < 20 && !stop_.load(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
        }
        if (stop_.load()) break;

        if (booster_enabled_.load()) {
            std::vector<logic::CustomGameProfile> customs = custom_profiles();
            std::optional<ActiveMatch> matched;
            UniqueHandle snap(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
            if (snap) {
                PROCESSENTRY32W pe{sizeof(pe)};
                if (Process32FirstW(snap.h, &pe)) {
                    do {
                        for (const auto& cp : customs) {
                            if (logic::iequals_wide(pe.szExeFile, cp.exe_name)) {
                                ActiveMatch m;
                                m.display_name = cp.exe_name;
                                m.summary = logic::format_custom_profile_summary(cp.high_priority, cp.purge_standby, cp.throttle_bg);
                                m.high_priority = cp.high_priority;
                                m.purge_standby = cp.purge_standby;
                                m.throttle_bg = cp.throttle_bg;
                                m.pid = pe.th32ProcessID;
                                matched = std::move(m);
                                break;
                            }
                        }
                        if (matched.has_value()) break;
                        auto prof = logic::lookup_game_auto_profile(pe.szExeFile);
                        if (prof.has_value()) {
                            ActiveMatch m;
                            m.display_name = std::wstring(prof->display_name);
                            m.summary = std::wstring(prof->summary);
                            m.high_priority = prof->high_priority;
                            m.purge_standby = prof->purge_standby;
                            m.throttle_bg = prof->throttle_bg;
                            m.pid = pe.th32ProcessID;
                            matched = std::move(m);
                            break;
                        }
                    } while (Process32NextW(snap.h, &pe));
                }
            }

            if (matched.has_value() && !was_boosting) {
                was_boosting = true;
                {
                    std::lock_guard lock(mtx_);
                    active_game_ = matched->display_name;
                    active_profile_summary_ = matched->summary;
                }
                long long freed = 0;
                if (matched->purge_standby) purge_standby_now(freed);
                if (matched->throttle_bg) throttle_background_apps();
                if (matched->high_priority) apply_game_priority(matched->pid);
                if (on_log_) {
                    on_log_(L"Auto-Profile active for " + matched->display_name +
                            L" (" + matched->summary + L", +" + std::to_wstring(freed) + L" MB purged)");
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

        if (idle_maint_enabled_.load() && !was_boosting) {
            auto now = std::chrono::steady_clock::now();
            if (now - last_idle_maint >= std::chrono::minutes(15)) {
                LASTINPUTINFO lii{sizeof(lii), 0};
                if (GetLastInputInfo(&lii)) {
                    DWORD idle_ms = GetTickCount() - lii.dwTime;
                    if (idle_ms >= kIdleMaintThresholdMs) {
                        long long freed = 0;
                        purge_standby_now(freed);
                        size_t tmp_rm = clean_stale_user_temp_files();
                        last_idle_maint = now;
                        if (on_log_) {
                            on_log_(L"Idle Maintenance (5m+ idle): purged +" + std::to_wstring(freed) +
                                    L" MB standby, removed " + std::to_wstring(tmp_rm) + L" stale temp files");
                        }
                    }
                }
            }
        }
    }
}

} // namespace maxopt
