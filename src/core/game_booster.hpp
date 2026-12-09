#pragma once

#include <windows.h>
#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

namespace maxopt {

class GameBooster {
public:
    explicit GameBooster(std::function<void(const std::wstring&)> on_log);
    ~GameBooster();

    void set_booster_enabled(bool enabled);
    void set_auto_purge_enabled(bool enabled);
    bool booster_enabled() const { return booster_enabled_.load(); }
    bool auto_purge_enabled() const { return auto_purge_enabled_.load(); }
    std::wstring active_game() const;
    std::wstring active_profile_status() const;

    static bool purge_standby_now(long long& freed_mb_out);

private:
    void loop();
    void throttle_background_apps();
    void restore_background_apps();
    void apply_game_priority(DWORD pid);
    void restore_game_priority();

    std::function<void(const std::wstring&)> on_log_;
    std::atomic<bool> stop_{false};
    std::atomic<bool> booster_enabled_{false};
    std::atomic<bool> auto_purge_enabled_{false};
    std::thread thread_;

    mutable std::mutex mtx_;
    std::wstring active_game_;
    std::wstring active_profile_summary_;
    DWORD active_game_pid_ = 0;
    DWORD saved_game_priority_ = 0;
    std::unordered_map<DWORD, DWORD> saved_priorities_;
};

} // namespace maxopt
