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
            L"v3.4.0",
            L"Minimalist Beginner UI Redesign, Drift Fix & Cleaner Navigation",
            {
                L"Redesigned the interface into a calm minimalist Dark Slate dashboard with a centered 1-Click Optimization hero button, Game Boost, Lag Reduction, and Cache Clean cards.",
                L"Added a clean Simple | Advanced segmented pill toggle: Simple Mode shows 4 streamlined tabs (Home, Troubleshooter, Restore, Settings) while Advanced Mode unlocks all 65 modules.",
                L"Removed Export/Import Profile clutter and fixed false tweak drift on restart (persisting reverts to disk and excluding one-shot maintenance actions & skipped tweaks)."
            }
        },
        {
            L"v3.3.0",
            L"3 New Modern Gaming Tweaks (65 Modules) & Discord Revert Fix",
            {
                L"Added DirectX Windowed Flip-Model & VRR Optimization (SwapEffectUpgradeEnable + VRROptimizeEnable) preserving AutoHDR.",
                L"Added Windows Recall AI Snapshot Blocker (official WindowsAI Group Policy keys) and Modern TCP Congestion Control (BBR2/CUBIC + AutoTuning Normal for fast IDM downloads).",
                L"Fixed DiscordGamingTweak::revert() so Minimize-to-Tray, Auto-Startup, and HW Acceleration restore cleanly and remove stale .fwb.bak backups."
            }
        },
        {
            L"v3.2.0",
            L"Beginner-Friendly Quick Start Home, Simple Mode & Troubleshooter Filters",
            {
                L"Added Quick Start Home as the default landing tab (Ctrl+1) with a guided 3-step setup strip (Backup -> Optimize -> Reboot) and goal-based presets (Balanced Gaming vs Competitive).",
                L"Added a Simple vs Advanced Mode toggle in the top bar (persisted in ui_settings.json) that hides Caution/Optional tweaks and shows plain impact tags and sub-tab summaries.",
                L"Added symptom category filter chips (Games & Anti-Cheat, Internet & Downloads, Windows & Settings, Audio/USB/GPU) and a live search box to the 31-Fix Troubleshooter."
            }
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
