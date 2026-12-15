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
            L"v3.2.0",
            L"Beginner-Friendly Quick Start Home, Simple Mode & Troubleshooter Filters",
            {
                L"Added Quick Start Home as the default landing tab (Ctrl+1) with a guided 3-step setup strip (Backup -> Optimize -> Reboot) and goal-based presets (Balanced Gaming vs Competitive).",
                L"Added a Simple vs Advanced Mode toggle in the top bar (persisted in ui_settings.json) that hides Caution/Optional tweaks and shows plain impact tags and sub-tab summaries.",
                L"Added symptom category filter chips (Games & Anti-Cheat, Internet & Downloads, Windows & Settings, Audio/USB/GPU) and a live search box to the 31-Fix Troubleshooter."
            }
        },
        {
            L"v3.1.0",
            L"Tactical Sharp HUD UI Redesign & Tactile Fix Animations",
            {
                L"Unified the entire app into a sharp-cornered Dark Slate tactical HUD (zero rounded corners, DWM square frame, corner micro-brackets, subtle top bevels).",
                L"Added tactile button press depth, expanding click pulses, active card laser scanners, completion light-sweeps, animated vector checkmarks, and FIXED repair badges.",
                L"Added silky 145ms cubic-eased tab glide transitions, smoother 60-240Hz scroll inertia, progress bar batch shimmer, and upgraded tactical toasts & modals."
            }
        },
        {
            L"v3.0.2",
            L"Fix Access Denied on SYSTEM-Protected Scheduled Tasks",
            {
                L"Added an automatic NT AUTHORITY\\SYSTEM one-shot helper fallback in Task Manager when direct COM put_Enabled returns Access Denied.",
                L"Fixes disabling/enabling UpdateOrchestrator tasks (Report policies, Schedule Scan, Schedule Scan Static Task, USO_UxBroker, etc.).",
                L"Wired the same SYSTEM fallback into Windows Update Disabler so UpdateOrchestrator tasks toggle cleanly without Access Denied."
            }
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
