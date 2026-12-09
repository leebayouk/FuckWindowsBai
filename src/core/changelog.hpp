#pragma once

#include <algorithm>
#include <array>
#include <string_view>
#include <vector>

namespace maxopt::logic {

struct ChangelogEntry {
    std::wstring_view version;
    std::wstring_view headline;
    std::array<std::wstring_view, 3> highlights;
};

inline std::vector<ChangelogEntry> recent_changelog(size_t max_count = 3) {
    static constexpr std::array<ChangelogEntry, 3> kEntries{{
        {
            L"v2.9.3",
            L"30-Fix Comprehensive Troubleshooter Expansion",
            {
                L"Expanded the Troubleshooter from 14 to 30 one-click repairs covering Wi-Fi/Hotspot, System Clock/NTP, Sleep/Power Plans, Xbox Game Bar, Notifications, OneDrive, Context Menu, and Webcam/Mic privacy.",
                L"Added targeted recovery fixes for Out-of-Memory/Pagefile/Compression, Disk/NVMe/USB mounts, VPN/Firewall/LAN sharing, Remote Desktop & WMI salvage, Mouse/Keyboard defaults, and Icon/Thumbnail cache rebuild.",
                L"Added dedicated Easy Anti-Cheat (EAC)/BattlEye/Ricochet recovery and Steam/Riot/Epic launcher config & HTML cache restoration."
            }
        },
        {
            L"v2.9.2",
            L"Sharp Tactical HUD Sidebar Brand Card",
            {
                L"Redesigned the top-left sidebar brand card into a sharp-cornered tactical HUD plate with recessed frame, subtle technical grid, top ruler ticks, and L-corner brackets.",
                L"Added centered emblem halo ring, bold FuckWindowsBai title, accented WINDOWS OPTIMIZER subtitle with flanking divider lines, and ONE-TIME RUN tagline.",
                L"Automatically adapts to all 4 Dark Slate Accent Color Presets (Emerald, Steel Blue, Amber, Monochrome) and scales cleanly at any DPI."
            }
        },
        {
            L"v2.9.1",
            L"Automatic Drift Recovery (One-Shot Logon Task & Launch Auto-Reapply)",
            {
                L"Added headless --reapply-drifted mode and an optional Auto-Reapply at Logon scheduled task (30s delay, Highest privileges) that silently restores any tweaks Windows Update reset and exits immediately.",
                L"Added an Auto-Reapply on Launch toggle in Profiles & Backups (persisted in ui_settings.json) to automatically restore drifted baseline tweaks when opening the app.",
                L"Updated JSON profile import to record imported tweak IDs into applied_baseline.json so imported setups are also protected against Windows resets."
            }
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
