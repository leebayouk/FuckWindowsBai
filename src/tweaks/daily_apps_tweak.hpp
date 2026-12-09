#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class DiscordGamingTweak : public ITweak {
public:
    std::wstring id() const override { return L"discord_gaming_opt"; }
    std::wstring name() const override { return L"Discord Gaming Optimizer (Clean Exit & Startup Off)"; }
    std::wstring description() const override {
        return L"Disables Discord Minimize-to-Tray and Auto-Startup while keeping Hardware Acceleration ON so clips and videos play smoothly.";
    }
    std::wstring what_it_does() const override {
        return L"Backs up %APPDATA%\\discord\\settings.json to settings.json.fwb.bak, sets MINIMIZE_TO_TRAY=false and OPEN_ON_STARTUP=false, and keeps enableHardwareAcceleration=true so embedded video/clip hardware decoding never freezes.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect the next time you restart Discord. Clicking X fully closes all 5-6 Discord background processes instead of idling in the tray, disables auto-start at boot, and ensures Hardware Acceleration stays ON so Discord clips and streams play without freezing.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores your original settings.json from settings.json.fwb.bak (or re-enables Minimize-to-Tray while keeping Hardware Acceleration ON). Restart Discord to apply.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Edits only Discord's local JSON config file without injecting hooks or modifying Discord binaries. Keeps Hardware Acceleration enabled to prevent clip/video playback freezes. Safely skips if Discord is not installed.";
    }
    Category category() const override { return Category::DailyApps; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

class SteamLowRamTweak : public ITweak {
public:
    std::wstring id() const override { return L"steam_low_ram"; }
    std::wstring name() const override { return L"Steam Low-RAM & WebHelper GPU Acceleration Off"; }
    std::wstring description() const override {
        return L"Disables GPU-accelerated web views, smooth scrolling, and H264 hardware decode inside steamwebhelper.exe to cut RAM and GPU usage.";
    }
    std::wstring what_it_does() const override {
        return L"Sets GPUAccelWebViewsV3=0, SmoothScrollWeb=0, and H264HWAccel=0 under HKCU\\Software\\Valve\\Steam so Steam's embedded Chromium web helpers stay lightweight while you play.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect the next time you restart Steam. Prevents steamwebhelper.exe from holding GPU contexts and extra VRAM in the background while your game is running. Store pages and library browsing keep working normally.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores GPUAccelWebViewsV3, SmoothScrollWeb, and H264HWAccel under HKCU\\Software\\Valve\\Steam from your snapshot (or defaults back to 1). Restart Steam to apply.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe and VAC-Safe. Uses Steam's own official HKCU user preference keys and never touches Steam binaries or game files.";
    }
    Category category() const override { return Category::DailyApps; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

class ChromiumBrowserDebloatTweak : public ITweak {
public:
    std::wstring id() const override { return L"chromium_browser_debloat"; }
    std::wstring name() const override { return L"Chromium Browsers Debloat (Chrome, Brave & Edge)"; }
    std::wstring description() const override {
        return L"Kills background mode after closing browsers, disables telemetry and network preloading, and enforces Memory Saver tab sleeping.";
    }
    std::wstring what_it_does() const override {
        return L"Writes official browser Group Policies under HKLM\\SOFTWARE\\Policies for Google Chrome, Brave, and Microsoft Edge: BackgroundModeEnabled=0, MetricsReportingEnabled=0, NetworkPredictionOptions=2 (no preloading), and HighEfficiencyModeEnabled=1 (Memory Saver ON).";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect the next time you restart Chrome, Brave, or Edge. Closing your browser actually terminates all background helper processes, open tabs sleep automatically to save RAM during matches, and browsers stop preloading links or sending telemetry.";
    }
    std::wstring on_disable_info() const override {
        return L"Deletes or restores all Chrome, Brave, and Edge policy keys from your snapshot. Restart your browser to return to stock behavior.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Uses official Chromium enterprise policy keys. Does not delete bookmarks, extensions, passwords, or history.";
    }
    Category category() const override { return Category::DailyApps; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

class SpotifyLightTweak : public ITweak {
public:
    std::wstring id() const override { return L"spotify_lightweight"; }
    std::wstring name() const override { return L"Spotify Lightweight Mode (GPU Accel & Auto-Start Off)"; }
    std::wstring description() const override {
        return L"Patches Spotify prefs to disable Hardware Acceleration, disable Windows startup launch, and exit cleanly on close.";
    }
    std::wstring what_it_does() const override {
        return L"Backs up %APPDATA%\\Spotify\\prefs to prefs.fwb.bak and sets ui.hardware_acceleration=false, app.autostart-mode=\"off\", and ui.exit_on_close=true.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect the next time you restart Spotify. Stops Spotify from reserving GPU compositor resources while playing music in the background, prevents it from launching at boot, and closes its processes cleanly when you click X.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores your original Spotify prefs file from prefs.fwb.bak (or re-enables ui.hardware_acceleration=true). Restart Spotify to apply.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Modifies only Spotify's local text prefs file. Safely skips if Spotify desktop is not installed.";
    }
    Category category() const override { return Category::DailyApps; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

class LauncherCleanExitTweak : public ITweak {
public:
    std::wstring id() const override { return L"riot_epic_clean_exit"; }
    std::wstring name() const override { return L"Riot Client & Epic Games Launcher Clean Exit"; }
    std::wstring description() const override {
        return L"Configures Riot Client and Epic Games Launcher to exit cleanly on close instead of hiding in the tray, without touching Vanguard.";
    }
    std::wstring what_it_does() const override {
        return L"Backs up and patches RiotClientSettings.yaml (close-action: exit) and EpicGamesLauncher GameUserSettings.ini (bMinimizeToSystemTray=False, bRunAtStartup=False) where installed.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect the next time you close Riot Client or Epic Games Launcher. Clicking X exits the launcher cleanly instead of keeping Chromium launcher processes idling in the system tray.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores your original RiotClientSettings.yaml and Epic GameUserSettings.ini from their .fwb.bak backups.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Never modifies vgc, vgk, or Riot Vanguard files. Only changes the launcher UI close/tray preference where installed.";
    }
    Category category() const override { return Category::DailyApps; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

class DailyAppCacheCleanerTweak : public ITweak {
public:
    std::wstring id() const override { return L"daily_app_cache_clean"; }
    std::wstring name() const override { return L"Daily App Cache Cleaner (Discord, Spotify, Steam, Browsers)"; }
    std::wstring description() const override {
        return L"Wipes bloated Chromium caches in Discord, Spotify, Steam, Epic, Chrome, Brave, and Edge without touching logins, cookies, or passwords.";
    }
    std::wstring what_it_does() const override {
        return L"Deletes unlocked cache files in Discord (Cache/Code Cache/GPUCache), Spotify (Storage), Steam (htmlcache), Epic (webcache), and Chrome/Brave/Edge (Cache_Data/Code Cache) while skipping symlinks and in-use files.";
    }
    std::wstring on_enable_info() const override {
        return L"Runs immediately and reports exact MB freed. Often reclaims 1 to 10+ GB of stale Chromium cache and speeds up Discord/Steam/browser startup. Logins, cookies, bookmarks, and game installs are never touched.";
    }
    std::wstring on_disable_info() const override {
        return L"No revert needed. Each app automatically rebuilds fresh cache files as you browse.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Strictly targets cache folders only; skips symlinks and files locked by currently running apps (close apps first for maximum cleanup).";
    }
    Category category() const override { return Category::DailyApps; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
