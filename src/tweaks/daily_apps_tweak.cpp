#include "tweaks/daily_apps_tweak.hpp"
#include "core/pure_logic.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

#include <shlobj.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

namespace maxopt {

namespace {
std::filesystem::path known_folder(REFKNOWNFOLDERID id) {
    wchar_t* raw = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &raw)) && raw) {
        std::filesystem::path p(raw);
        CoTaskMemFree(raw);
        return p;
    }
    return {};
}

bool read_file_text(const std::filesystem::path& p, std::string& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

bool write_file_text(const std::filesystem::path& p, const std::string& data) {
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write(data.data(), static_cast<std::streamsize>(data.size()));
    return f.good();
}

void ensure_backup(const std::filesystem::path& p) {
    std::error_code ec;
    auto bak = p;
    bak += L".fwb.bak";
    if (!std::filesystem::exists(bak, ec) && std::filesystem::exists(p, ec)) {
        std::filesystem::copy_file(p, bak, std::filesystem::copy_options::overwrite_existing, ec);
    }
}

bool restore_backup(const std::filesystem::path& p) {
    std::error_code ec;
    auto bak = p;
    bak += L".fwb.bak";
    if (std::filesystem::exists(bak, ec)) {
        std::filesystem::copy_file(bak, p, std::filesystem::copy_options::overwrite_existing, ec);
        return !ec;
    }
    return false;
}

unsigned long long measure_dir_bytes(const std::filesystem::path& dir) {
    unsigned long long total = 0;
    std::error_code ec;
    if (!std::filesystem::exists(dir, ec)) return 0;
    for (auto it = std::filesystem::recursive_directory_iterator(
             dir, std::filesystem::directory_options::skip_permission_denied, ec);
         it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) { ec.clear(); continue; }
        std::error_code f_ec;
        if (it->is_symlink(f_ec) || it.depth() >= 4) { it.disable_recursion_pending(); if (it->is_symlink(f_ec)) continue; }
        if (it->is_regular_file(f_ec) && !f_ec) {
            auto sz = it->file_size(f_ec);
            if (!f_ec) total += sz;
        }
    }
    return total;
}

// ---------- 1. Discord ----------
std::filesystem::path discord_settings_path() {
    auto roaming = known_folder(FOLDERID_RoamingAppData);
    return roaming.empty() ? std::filesystem::path{} : (roaming / L"discord" / L"settings.json");
}

// ---------- 2. Steam ----------
constexpr wchar_t kSteamKey[] = L"Software\\Valve\\Steam";
constexpr const wchar_t* kSteamZeroVals[] = {
    L"GPUAccelWebViewsV3",
    L"SmoothScrollWeb",
    L"H264HWAccel"
};

// ---------- 3. Chromium Browsers ----------
struct BrowserPolicy {
    const wchar_t* subkey;
    const wchar_t* value;
    DWORD target;
};

const BrowserPolicy kBrowserPolicies[] = {
    {L"SOFTWARE\\Policies\\Google\\Chrome", L"BackgroundModeEnabled", 0},
    {L"SOFTWARE\\Policies\\Google\\Chrome", L"MetricsReportingEnabled", 0},
    {L"SOFTWARE\\Policies\\Google\\Chrome", L"NetworkPredictionOptions", 2},
    {L"SOFTWARE\\Policies\\Google\\Chrome", L"HighEfficiencyModeEnabled", 1},
    {L"SOFTWARE\\Policies\\BraveSoftware\\Brave", L"BackgroundModeEnabled", 0},
    {L"SOFTWARE\\Policies\\BraveSoftware\\Brave", L"MetricsReportingEnabled", 0},
    {L"SOFTWARE\\Policies\\BraveSoftware\\Brave", L"NetworkPredictionOptions", 2},
    {L"SOFTWARE\\Policies\\BraveSoftware\\Brave", L"HighEfficiencyModeEnabled", 1},
    {L"SOFTWARE\\Policies\\Microsoft\\Edge", L"BackgroundModeEnabled", 0},
    {L"SOFTWARE\\Policies\\Microsoft\\Edge", L"MetricsReportingEnabled", 0},
    {L"SOFTWARE\\Policies\\Microsoft\\Edge", L"NetworkPredictionOptions", 2},
    {L"SOFTWARE\\Policies\\Microsoft\\Edge", L"HighEfficiencyModeEnabled", 1}
};

// ---------- 4. Spotify ----------
std::filesystem::path spotify_prefs_path() {
    auto roaming = known_folder(FOLDERID_RoamingAppData);
    return roaming.empty() ? std::filesystem::path{} : (roaming / L"Spotify" / L"prefs");
}

// ---------- 5. Riot & Epic ----------
std::filesystem::path riot_settings_path() {
    auto local = known_folder(FOLDERID_LocalAppData);
    return local.empty() ? std::filesystem::path{} : (local / L"Riot Games" / L"Riot Client" / L"Config" / L"RiotClientSettings.yaml");
}

std::filesystem::path epic_settings_path() {
    auto local = known_folder(FOLDERID_LocalAppData);
    return local.empty() ? std::filesystem::path{} : (local / L"EpicGamesLauncher" / L"Saved" / L"Config" / L"Windows" / L"GameUserSettings.ini");
}

// ---------- 6. Daily App Caches ----------
std::vector<std::filesystem::path> daily_cache_targets() {
    std::vector<std::filesystem::path> dirs;
    auto roaming = known_folder(FOLDERID_RoamingAppData);
    auto local = known_folder(FOLDERID_LocalAppData);

    if (!roaming.empty()) {
        dirs.push_back(roaming / L"discord" / L"Cache");
        dirs.push_back(roaming / L"discord" / L"Code Cache");
        dirs.push_back(roaming / L"discord" / L"GPUCache");
    }
    if (!local.empty()) {
        dirs.push_back(local / L"Spotify" / L"Storage");
        dirs.push_back(local / L"Steam" / L"htmlcache");
        dirs.push_back(local / L"EpicGamesLauncher" / L"Saved" / L"webcache");
        dirs.push_back(local / L"EpicGamesLauncher" / L"Saved" / L"webcache_4430");
        dirs.push_back(local / L"Google" / L"Chrome" / L"User Data" / L"Default" / L"Cache" / L"Cache_Data");
        dirs.push_back(local / L"Google" / L"Chrome" / L"User Data" / L"Default" / L"Code Cache");
        dirs.push_back(local / L"BraveSoftware" / L"Brave-Browser" / L"User Data" / L"Default" / L"Cache" / L"Cache_Data");
        dirs.push_back(local / L"BraveSoftware" / L"Brave-Browser" / L"User Data" / L"Default" / L"Code Cache");
        dirs.push_back(local / L"Microsoft" / L"Edge" / L"User Data" / L"Default" / L"Cache" / L"Cache_Data");
        dirs.push_back(local / L"Microsoft" / L"Edge" / L"User Data" / L"Default" / L"Code Cache");
    }
    return dirs;
}
} // namespace

// ===================== 1. DiscordGamingTweak =====================

TweakState DiscordGamingTweak::inspect(std::wstring& detail_out) {
    auto p = discord_settings_path();
    std::string body;
    if (p.empty() || !read_file_text(p, body)) {
        detail_out = L"Discord settings.json not found (not installed)";
        return TweakState::Default;
    }
    auto hw = logic::read_json_bool_field(body, "enableHardwareAcceleration");
    auto tray = logic::read_json_bool_field(body, "MINIMIZE_TO_TRAY");
    auto start = logic::read_json_bool_field(body, "OPEN_ON_STARTUP");

    if (hw && !*hw) {
        detail_out = L"Hardware Acceleration is OFF (can freeze clips) - click Apply to restore";
        return TweakState::Partial;
    }

    int hits = 0;
    if (tray && !*tray) ++hits;
    if (start && !*start) ++hits;

    detail_out = std::to_wstring(hits) + L"/2 Discord flags set (Clean Exit, Startup Off; HW Accel ON)";
    if (hits == 2) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult DiscordGamingTweak::apply(SnapshotManager&) {
    auto p = discord_settings_path();
    std::string body;
    if (p.empty() || !read_file_text(p, body)) {
        return {true, false, L"Discord not installed; skipped safely"};
    }
    ensure_backup(p);
    body = logic::patch_json_bool_field(body, "enableHardwareAcceleration", true);
    body = logic::patch_json_bool_field(body, "MINIMIZE_TO_TRAY", false);
    body = logic::patch_json_bool_field(body, "OPEN_ON_STARTUP", false);
    if (!write_file_text(p, body)) {
        return {false, false, L"Failed to write Discord settings.json (close Discord and retry)"};
    }
    return {true, false, L"Patched Discord settings.json (Clean Exit & Startup off, HW Accel ON for clips; restart Discord)"};
}

TweakResult DiscordGamingTweak::revert(SnapshotManager&) {
    auto p = discord_settings_path();
    if (p.empty()) return {true, false, L"Discord not installed"};
    restore_backup(p);
    std::error_code ec;
    auto bak = p;
    bak += L".fwb.bak";
    std::filesystem::remove(bak, ec);

    std::string body;
    if (!read_file_text(p, body)) return {true, false, L"Discord settings.json not present"};
    body = logic::patch_json_bool_field(body, "enableHardwareAcceleration", true);
    body = logic::patch_json_bool_field(body, "MINIMIZE_TO_TRAY", true);
    body = logic::patch_json_bool_field(body, "OPEN_ON_STARTUP", true);
    if (!write_file_text(p, body)) {
        return {false, false, L"Failed to write Discord settings.json (close Discord completely first and retry)"};
    }
    return {true, false, L"Restored Discord Minimize-to-Tray, Auto-Startup & HW Acceleration (close Discord first if it was open)"};
}

// ===================== 2. SteamLowRamTweak =====================

TweakState SteamLowRamTweak::inspect(std::wstring& detail_out) {
    HKEY raw = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kSteamKey, 0, KEY_QUERY_VALUE, &raw) != ERROR_SUCCESS) {
        detail_out = L"Steam registry key not found (not installed)";
        return TweakState::Default;
    }
    RegCloseKey(raw);

    size_t hits = 0;
    constexpr size_t total = sizeof(kSteamZeroVals) / sizeof(kSteamZeroVals[0]);
    for (const wchar_t* v : kSteamZeroVals) {
        auto cur = reg::read_dword(HKEY_CURRENT_USER, kSteamKey, v);
        if (cur && *cur == 0) ++hits;
    }
    detail_out = std::to_wstring(hits) + L"/" + std::to_wstring(total) + L" Steam webhelper GPU/scroll flags disabled";
    if (hits == total) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult SteamLowRamTweak::apply(SnapshotManager& snap) {
    HKEY raw = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kSteamKey, 0, KEY_QUERY_VALUE, &raw) != ERROR_SUCCESS) {
        return {true, false, L"Steam not installed; skipped safely"};
    }
    RegCloseKey(raw);

    size_t ok = 0;
    for (const wchar_t* v : kSteamZeroVals) {
        snap.record_reg_dword(HKEY_CURRENT_USER, kSteamKey, v);
        if (reg::write_dword(HKEY_CURRENT_USER, kSteamKey, v, 0) == ERROR_SUCCESS) ++ok;
    }
    return {ok > 0, false, L"Applied " + std::to_wstring(ok) + L"/3 Steam low-RAM webhelper tweaks (restart Steam)"};
}

TweakResult SteamLowRamTweak::revert(SnapshotManager& snap) {
    for (const wchar_t* v : kSteamZeroVals) {
        auto rec = snap.find_reg(HKEY_CURRENT_USER, kSteamKey, v);
        reg::write_dword(HKEY_CURRENT_USER, kSteamKey, v, (rec && rec->existed) ? rec->dword_val : 1);
    }
    return {true, false, L"Restored Steam webhelper GPU acceleration defaults"};
}

// ===================== 3. ChromiumBrowserDebloatTweak =====================

TweakState ChromiumBrowserDebloatTweak::inspect(std::wstring& detail_out) {
    size_t hits = 0;
    constexpr size_t total = sizeof(kBrowserPolicies) / sizeof(kBrowserPolicies[0]);
    for (const auto& p : kBrowserPolicies) {
        auto cur = reg::read_dword(HKEY_LOCAL_MACHINE, p.subkey, p.value);
        if (cur && *cur == p.target) ++hits;
    }
    detail_out = std::to_wstring(hits) + L"/" + std::to_wstring(total) + L" Chrome/Brave/Edge policies active";
    if (hits == total) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult ChromiumBrowserDebloatTweak::apply(SnapshotManager& snap) {
    size_t ok = 0;
    for (const auto& p : kBrowserPolicies) {
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, p.subkey, p.value);
        if (reg::write_dword(HKEY_LOCAL_MACHINE, p.subkey, p.value, p.target) == ERROR_SUCCESS) ++ok;
    }
    return {ok > 0, false, L"Applied " + std::to_wstring(ok) + L"/12 Chrome, Brave & Edge debloat/Memory Saver policies"};
}

TweakResult ChromiumBrowserDebloatTweak::revert(SnapshotManager& snap) {
    for (const auto& p : kBrowserPolicies) {
        auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, p.subkey, p.value);
        if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, p.subkey, p.value, rec->dword_val);
        else reg::delete_value(HKEY_LOCAL_MACHINE, p.subkey, p.value);
    }
    return {true, false, L"Reverted Chrome, Brave & Edge policies from snapshot"};
}

// ===================== 4. SpotifyLightTweak =====================

TweakState SpotifyLightTweak::inspect(std::wstring& detail_out) {
    auto p = spotify_prefs_path();
    std::string body;
    if (p.empty() || !read_file_text(p, body)) {
        detail_out = L"Spotify prefs not found (not installed)";
        return TweakState::Default;
    }
    auto hw = logic::read_kv_line(body, "ui.hardware_acceleration", '=');
    auto auto_s = logic::read_kv_line(body, "app.autostart-mode", '=');
    auto exit_c = logic::read_kv_line(body, "ui.exit_on_close", '=');

    int hits = 0;
    if (hw && *hw == "false") ++hits;
    if (auto_s && *auto_s == "\"off\"") ++hits;
    if (exit_c && *exit_c == "true") ++hits;

    detail_out = std::to_wstring(hits) + L"/3 Spotify lightweight flags set";
    if (hits == 3) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult SpotifyLightTweak::apply(SnapshotManager&) {
    auto p = spotify_prefs_path();
    std::string body;
    if (p.empty() || !read_file_text(p, body)) {
        return {true, false, L"Spotify desktop not installed; skipped safely"};
    }
    ensure_backup(p);
    body = logic::patch_kv_line(body, "ui.hardware_acceleration", "false", '=', false);
    body = logic::patch_kv_line(body, "app.autostart-mode", "\"off\"", '=', false);
    body = logic::patch_kv_line(body, "ui.exit_on_close", "true", '=', false);
    if (!write_file_text(p, body)) {
        return {false, false, L"Failed to write Spotify prefs (close Spotify and retry)"};
    }
    return {true, false, L"Patched Spotify prefs (HW Accel off, Auto-Start off, Clean Exit; restart Spotify)"};
}

TweakResult SpotifyLightTweak::revert(SnapshotManager&) {
    auto p = spotify_prefs_path();
    if (p.empty()) return {true, false, L"Spotify not installed"};
    if (restore_backup(p)) {
        return {true, false, L"Restored original Spotify prefs from backup"};
    }
    std::string body;
    if (!read_file_text(p, body)) return {true, false, L"Spotify prefs not present"};
    body = logic::patch_kv_line(body, "ui.hardware_acceleration", "true", '=', false);
    write_file_text(p, body);
    return {true, false, L"Re-enabled Spotify Hardware Acceleration"};
}

// ===================== 5. LauncherCleanExitTweak =====================

TweakState LauncherCleanExitTweak::inspect(std::wstring& detail_out) {
    int present = 0, tuned = 0;

    auto riot = riot_settings_path();
    std::string rbody;
    if (!riot.empty() && read_file_text(riot, rbody)) {
        ++present;
        auto ca = logic::read_kv_line(rbody, "close-action", ':');
        if (ca && *ca == "exit") ++tuned;
    }

    auto epic = epic_settings_path();
    std::string ebody;
    if (!epic.empty() && read_file_text(epic, ebody)) {
        ++present;
        auto mt = logic::read_kv_line(ebody, "bMinimizeToSystemTray", '=');
        if (mt && *mt == "False") ++tuned;
    }

    if (present == 0) {
        detail_out = L"Riot Client / Epic config files not found";
        return TweakState::Default;
    }
    detail_out = std::to_wstring(tuned) + L"/" + std::to_wstring(present) + L" installed launcher(s) set to clean exit";
    if (tuned == present) return TweakState::Applied;
    if (tuned > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult LauncherCleanExitTweak::apply(SnapshotManager&) {
    int patched = 0;

    auto riot = riot_settings_path();
    std::string rbody;
    if (!riot.empty() && read_file_text(riot, rbody)) {
        ensure_backup(riot);
        rbody = logic::patch_kv_line(rbody, "close-action", "exit", ':', true);
        if (write_file_text(riot, rbody)) ++patched;
    }

    auto epic = epic_settings_path();
    std::string ebody;
    if (!epic.empty() && read_file_text(epic, ebody)) {
        ensure_backup(epic);
        ebody = logic::patch_kv_line(ebody, "bMinimizeToSystemTray", "False", '=', false);
        ebody = logic::patch_kv_line(ebody, "bRunAtStartup", "False", '=', false);
        if (write_file_text(epic, ebody)) ++patched;
    }

    if (patched == 0) {
        return {true, false, L"Neither Riot Client nor Epic config found; skipped safely"};
    }
    return {true, false, L"Configured " + std::to_wstring(patched) + L" launcher(s) for clean exit (no tray idle)"};
}

TweakResult LauncherCleanExitTweak::revert(SnapshotManager&) {
    int restored = 0;
    auto riot = riot_settings_path();
    if (!riot.empty() && restore_backup(riot)) ++restored;
    auto epic = epic_settings_path();
    if (!epic.empty() && restore_backup(epic)) ++restored;
    return {true, false, L"Restored " + std::to_wstring(restored) + L" launcher config(s) from backup"};
}

// ===================== 6. DailyAppCacheCleanerTweak =====================

TweakState DailyAppCacheCleanerTweak::inspect(std::wstring& detail_out) {
    unsigned long long bytes = 0;
    for (const auto& d : daily_cache_targets()) bytes += measure_dir_bytes(d);
    unsigned long long mb = bytes / (1024ULL * 1024ULL);
    detail_out = std::to_wstring(mb) + L" MB in Discord, Spotify, Steam, Epic & Browser caches";
    return (mb < 50) ? TweakState::Applied : TweakState::Default;
}

TweakResult DailyAppCacheCleanerTweak::apply(SnapshotManager&) {
    auto targets = daily_cache_targets();
    unsigned long long before = 0;
    for (const auto& d : targets) before += measure_dir_bytes(d);

    size_t deleted = 0;
    for (const auto& dir : targets) {
        std::error_code ec;
        if (!std::filesystem::exists(dir, ec)) continue;
        for (auto it = std::filesystem::directory_iterator(
                 dir, std::filesystem::directory_options::skip_permission_denied, ec);
             it != std::filesystem::directory_iterator(); it.increment(ec)) {
            if (ec) { ec.clear(); continue; }
            std::error_code sym_ec;
            if (it->is_symlink(sym_ec)) continue;
            std::error_code rm_ec;
            auto cnt = std::filesystem::remove_all(it->path(), rm_ec);
            if (cnt > 0 && cnt != static_cast<std::uintmax_t>(-1)) {
                deleted += static_cast<size_t>(cnt);
            }
        }
    }

    unsigned long long after = 0;
    for (const auto& d : targets) after += measure_dir_bytes(d);
    unsigned long long freed_mb = (before > after) ? ((before - after) / (1024ULL * 1024ULL)) : 0;
    return {true, false, L"Cleared " + std::to_wstring(deleted) + L" cache item(s), freed ~" + std::to_wstring(freed_mb) + L" MB"};
}

TweakResult DailyAppCacheCleanerTweak::revert(SnapshotManager&) {
    return {true, false, L"Daily app caches regenerate automatically as you use each app"};
}

} // namespace maxopt
