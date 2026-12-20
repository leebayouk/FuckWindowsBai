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
            L"v3.9.3",
            L"Zero-Churn 60fps Tools UI, Clipboard Paste, Exact AMD Binary Restore & CI Guard",
            {
                L"Eliminated redundant 60fps vector copies in System Tools via lightweight engine count getters, fixed Safe Gaming progress bars to respect laptop/RAM/HDD hardware skips, and added LR_SHARED icon cleanup plus titlebar double-click maximize.",
                L"Added Ctrl+V clipboard paste and Ctrl+Backspace/Ctrl+U clear across all 4 custom text inputs, fixed Space key interference while searching, added keyboard scrolling in Info/What's New/Log modals, and capped session.log growth with 1 MB rotation.",
                L"Wired exact REG_BINARY snapshot restore into AmdDriverLatencyTweak (TFQ, SurfaceFormatReplacements, Tessellation_OPTION), centralized shared UTF-8/process helpers in win_raii.hpp, and added tag-vs-version verification to GitHub Actions."
            }
        },
        {
            L"v3.9.2",
            L"CNG SHA-256 Update Verification, Scrollable Session Log, Native Cursors & Speed",
            {
                L"Added native Windows CNG (bcrypt) SHA-256 checksum verification to AutoUpdater against each release's SHA256SUMS.txt asset, blocking corrupted or tampered downloads before extraction.",
                L"Fixed What's New scrollbar fade-in, upgraded Session Log to a full scrollable 200-line viewer with Copy Log and Open Log File buttons, and added cached WM_SETCURSOR feedback (Hand on controls, I-Beam on search inputs).",
                L"Depth-capped Daily App cache inspection to 4 levels, added automatic snapshot rotation (keeps the 10 newest snapshot_*.json files), and pre-reserved Direct2D hit buffers for zero per-frame reallocations."
            }
        },
        {
            L"v3.9.1",
            L"UI Clipping & Alignment Polish, Smart Category Revert & Process Wait Guards",
            {
                L"Added D2D1_DRAW_TEXT_OPTIONS_CLIP and DirectWrite ellipsis trimming on single-line fonts, fixed header brand/version alignment, separated Bloatware AV card body hit-rect from Edit AV List, widened Settings button spacing, and made the What's New modal dynamically measured and scrollable.",
                L"Wired sys_now.has_ssd into Home and Category progress bars, made revert_category() skip tweaks already at stock defaults, added auto-snapshot guards to Game Boost and Lag Reduction presets, and checked WAIT_OBJECT_0 before GetExitCodeProcess across all 12 child-process runners.",
                L"Added all 13 remaining hover tooltips (Startup, AppX, Tasks, Search clear, Reboot banner) and synced all UI/README/workflow strings to 70 modules and 32-Fix Troubleshooter."
            }
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
