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
            L"v2.8.0",
            L"Live Monitor Tab, Shader Cache Cleaner, Smart Preset & Accent Themes",
            {
                L"Added Live Tools -> Monitor with GPU Shader Cache & Crash-Dump Cleaner, 4-sample ICMP Live Ping & Jitter Monitor, and Top Background RAM Inspector.",
                L"Added Hardware-Aware Smart Preset (detects battery laptops, 8 GB RAM, and SSD/NVMe) plus Idle Standby & Temp Maintenance (runs only after 5m+ idle).",
                L"Added 4 Dark Slate Accent Color Presets (Emerald, Steel Blue, Amber, Monochrome) in Profiles & Backups, saved automatically to ui_settings.json."
            }
        },
        {
            L"v2.7.0",
            L"Custom Per-Game Profiles, Live Health Auto-Refresh, Slim Scrollbars & UI Split",
            {
                L"Added Custom Per-Game Auto-Profiles tab under Live Tools with inline .exe entry, Browse picker, per-game rule toggles, and JSON persistence.",
                L"Added 2-second live auto-refresh for System Health (timer resolution, free RAM, active power plan, process count) when visible, plus smooth progress bar interpolation.",
                L"Added slim auto-fading draggable scrollbars (main view & info modal) and split window.cpp into window_core.cpp, window_render.cpp, and window_modals.cpp."
            }
        },
        {
            L"v2.6.0",
            L"D3D11 DXGI Flip-Model, Smooth Animations, Drift Detector & Live Metrics",
            {
                L"Upgraded rendering to D3D11 + DXGI 1.2 Flip-Model with VSync QPC timing, smooth scrolling, sliding nav/tab bars, hover fades, modal scale-in, and Up/Down/Enter/Space keyboard navigation.",
                L"Added Tweak Drift Detector (post-Windows-Update recovery) with a top-bar amber Drift pill and one-click Re-Apply Drifted button in Profiles & Backups.",
                L"Added Live System Health readout (timer resolution, free RAM, active power plan, process count) and 10 Per-Game Auto-Profiles in Game Booster."
            }
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
