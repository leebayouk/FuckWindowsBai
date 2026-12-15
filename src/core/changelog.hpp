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
            L"v3.7.0",
            L"Diagnostics, Per-Game Optimizer, Selective Undo, CLI & Code Cleanup (69 Modules)",
            {
                L"Added Monitor Refresh Rate Detector (1-click max Hz fix), Before vs After optimization summary, Game Drive SSD/free-space health check, and live Anti-Cheat conflict warnings.",
                L"Added Per-Game Optimizer (Steam/Epic/Riot scan for High-Perf GPU preserving AutoHDR + IFEO High CPU Priority), Selective Undo list in Restore, separated HAGS into its own optional toggle, Weekly Cache Cleanup task, and --balanced/--clean/--reapply CLI flags.",
                L"Cleaned up dead UI code (unused DirectWrite font allocations and no-op HUD bracket calls), fixed Simple Mode Monitor shortcut, and fixed sub-tab underline sync on window resize."
            }
        },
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
            L"Spring-Physics Smooth Animations & 3 New Gaming Tweaks",
            {
                L"Upgraded UI motion with frame-rate-independent spring physics on the sidebar selection pill and Simple | Advanced toggle, staggered quintic card cascades, tactile hover lift, and softer 360ms click ripples.",
                L"Added Disable UWP Background Apps Globally and Disable Windows Fast Startup (both Vanguard-Safe & Balanced-Safe) for cleaner kernel boots and fewer frametime hitches.",
                L"Added Disable Core Isolation (HVCI) & VBS Overhead as an Optional/Caution tweak in Advanced Mode for 5-10% higher CPU/1% lows in heavy DX12 games."
            }
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
