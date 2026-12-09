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
            L"v2.5.2",
            L"4-Tab Layout, Update Progress Bar, Action Animations & 14 Repairs",
            {
                L"Removed Dashboard and categorized all features into 4 sections (Performance, Debloat, Live Tools, Profiles & Backups) with top-bar Ctrl+F Global Search.",
                L"Added animated Update Progress overlay bar, animated Working pill + slide-in Toast notifications + card flash feedback when applying tweaks, and reliable .old auto-updater swap.",
                L"Expanded Troubleshooter from 9 to 14 one-click repairs (added GPU/MPO/HAGS reset, USB/Controller power reset, ClearType/Visuals reset, Defender Security reset, and Vanguard/BCD recovery)."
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
        },
        {
            L"v2.5.0",
            L"Sub-Tab Navigation, Daily Apps Debloat, Access-Denied Fix & What's New",
            {
                L"Added sub-tabs, per-category Apply/Revert, Ctrl+F global search, and Changed/Reboot audit filters.",
                L"Added Daily Apps tab (Discord, Steam, Chrome/Brave/Edge, Spotify, Riot/Epic clean exit, and Daily App Cache Cleaner) plus What's New modal.",
                L"Fixed Access Denied on locked services via 3-stage SCM + registry ownership elevation, and upgraded '?' modals into scrollable 4-section guides."
            }
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
