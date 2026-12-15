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
            L"v3.6.0",
            L"Bundled Lato Typography, Mouse Precision Untouched & No-Cache Updater",
            {
                L"Bundled Lato (Regular, SemiBold, Bold) directly inside the EXE via DirectWrite in-memory font loading so typography stays crisp on Windows 10 and 11.",
                L"Removed Enhance Pointer Precision changes from Keyboard & HID Input Buffer Latency Tuning so tweaks never alter Windows mouse acceleration or sensitivity.",
                L"Added Cache-Control: no-cache headers to the in-app GitHub release updater so newly published releases are detected immediately."
            }
        },
        {
            L"v3.5.0",
            L"Spring-Physics Smooth Animations & 3 New Gaming Tweaks (68 Modules)",
            {
                L"Upgraded UI motion with frame-rate-independent spring physics on the sidebar selection pill and Simple | Advanced toggle, staggered quintic card cascades, tactile hover lift, and softer 360ms click ripples.",
                L"Added Disable UWP Background Apps Globally and Disable Windows Fast Startup (both Vanguard-Safe & Balanced-Safe) for cleaner kernel boots and fewer frametime hitches.",
                L"Added Disable Core Isolation (HVCI) & VBS Overhead as an Optional/Caution tweak in Advanced Mode for 5-10% higher CPU/1% lows in heavy DX12 games."
            }
        },
        {
            L"v3.4.0",
            L"Minimalist Beginner UI Redesign, Drift Fix & Cleaner Navigation",
            {
                L"Redesigned the interface into a calm minimalist Dark Slate dashboard with a centered 1-Click Optimization hero button, Game Boost, Lag Reduction, and Cache Clean cards.",
                L"Added a clean Simple | Advanced segmented pill toggle: Simple Mode shows 4 streamlined tabs (Home, Troubleshooter, Restore, Settings) while Advanced Mode unlocks all modules.",
                L"Removed Export/Import Profile clutter and fixed false tweak drift on restart (persisting reverts to disk and excluding one-shot maintenance actions & skipped tweaks)."
            }
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
