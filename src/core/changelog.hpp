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
            L"v2.9.1",
            L"Automatic Drift Recovery (One-Shot Logon Task & Launch Auto-Reapply)",
            {
                L"Added headless --reapply-drifted mode and an optional Auto-Reapply at Logon scheduled task (30s delay, Highest privileges) that silently restores any tweaks Windows Update reset and exits immediately.",
                L"Added an Auto-Reapply on Launch toggle in Profiles & Backups (persisted in ui_settings.json) to automatically restore drifted baseline tweaks when opening the app.",
                L"Updated JSON profile import to record imported tweak IDs into applied_baseline.json so imported setups are also protected against Windows resets."
            }
        },
        {
            L"v2.9.0",
            L"Pure One-Time-Run Optimizer (Zero Background Residency)",
            {
                L"Removed Game Booster, Auto-Purge RAM, Idle Maintenance, Custom Per-Game Profiles, and system tray residency so the app runs strictly on-demand with zero background threads.",
                L"Streamlined Tools into 5 focused tabs (Startup, AppX, Tasks, Repairs, Monitor) alongside the Live System Health readout.",
                L"Retained all D3D11 DXGI Flip-Model animations, Hardware-Aware Smart Preset, Tweak Drift Detector, Accent Color Presets, and Monitor tools."
            }
        },
        {
            L"v2.8.0",
            L"Live Monitor Tab, Shader Cache Cleaner, Smart Preset & Accent Themes",
            {
                L"Added Tools -> Monitor with GPU Shader Cache & Crash-Dump Cleaner, 4-sample ICMP Live Ping & Jitter Monitor, and Top Background RAM Inspector.",
                L"Added Hardware-Aware Smart Preset (detects battery laptops, 8 GB RAM, and SSD/NVMe) to protect battery life and 8 GB systems.",
                L"Added 4 Dark Slate Accent Color Presets (Emerald, Steel Blue, Amber, Monochrome) in Profiles & Backups, saved automatically to ui_settings.json."
            }
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
