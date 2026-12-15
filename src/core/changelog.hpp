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
            L"v3.8.0",
            L"Toggle Switches, Ctrl+K Palette, Sparklines, Scroll Fades & Window Memory",
            {
                L"Replaced separate Apply/Revert tweak buttons with smooth spring-animated toggle switches, added expandable inline card drawers (What it does + Safety), mouse-tracking border spotlights, and 24px scroll edge fades.",
                L"Added the Quick Command Palette (Ctrl+K) to jump to any tweak, repair, game, or action, plus in-button live module progress on Home and real-time ICMP ping & RAM vector sparklines in Monitor.",
                L"Added persistent window size/position/maximized memory, optional Windows 11 22H2+ Mica backdrop toggle, elevated dark-mode hairlines, and Reduced Motion toggle (auto-respecting Windows animation settings)."
            }
        },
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
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
