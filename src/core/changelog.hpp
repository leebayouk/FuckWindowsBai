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
            L"v2.5.3",
            L"Rate-Limit-Free Updater, Calm Monochrome UI & Stability Fixes",
            {
                L"Added GitHub /releases/latest redirect fallback when api.github.com hits HTTP 403/429 rate limits, and fixed HTTP errors showing as red ERROR toasts.",
                L"Redesigned UI with smooth grayscale text antialiasing and a calm monochrome slate palette reserving amber/red strictly for warnings and errors.",
                L"Fixed search clear 'x' and toast click z-order, Esc filter reset, update overlay input lock, thread-safe live scans, REG_EXPAND_SZ backups, and driver labels."
            }
        },
        {
            L"v2.5.2",
            L"4-Tab Layout, Update Progress Bar, Action Animations & 14 Repairs",
            {
                L"Removed Dashboard and categorized all features into 4 sections (Performance, Debloat, Live Tools, Profiles & Backups) with top-bar Ctrl+F Global Search.",
                L"Added animated Update Progress overlay bar, animated Working pill + slide-in Toast notifications + card flash feedback when applying tweaks, and reliable .old auto-updater swap.",
                L"Expanded Troubleshooter from 9 to 14 one-click repairs (GPU/MPO/HAGS, USB power, ClearType/Visuals, Defender Security, and Vanguard/BCD recovery)."
            }
        },
        {
            L"v2.5.1",
            L"Troubleshooter, Snip & Sketch / Discord Fixes & Hover Tooltips",
            {
                L"Added Live Tools -> Troubleshooter with 9 one-click repairs and Windows System Restore shortcut.",
                L"Protected Snip & Sketch (Win+Shift+S / CaptureService) and Clipboard History (cbdhsvc), and kept Discord Hardware Acceleration ON so clips play smoothly.",
                L"Added floating hover tooltips across controls/tabs, renamed Procs pill to Processes, and updated GitHub Actions to Node 24."
            }
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
