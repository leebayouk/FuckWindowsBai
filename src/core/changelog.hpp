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
            L"v3.9.1",
            L"UI Clipping & Alignment Polish, Smart Category Revert & Process Wait Guards",
            {
                L"Added D2D1_DRAW_TEXT_OPTIONS_CLIP and DirectWrite ellipsis trimming on single-line fonts, fixed header brand/version alignment, separated Bloatware AV card body hit-rect from Edit AV List, widened Settings button spacing, and made the What's New modal dynamically measured and scrollable.",
                L"Wired sys_now.has_ssd into Home and Category progress bars, made revert_category() skip tweaks already at stock defaults, added auto-snapshot guards to Game Boost and Lag Reduction presets, and checked WAIT_OBJECT_0 before GetExitCodeProcess across all 12 child-process runners.",
                L"Added all 13 remaining hover tooltips (Startup, AppX, Tasks, Search clear, Reboot banner) and synced all UI/README/workflow strings to 70 modules and 32-Fix Troubleshooter."
            }
        },
        {
            L"v3.9.0",
            L"Instant AppX Inspection, Direct Custom AV Editor, Smart Revert & Release LTCG",
            {
                L"Replaced PowerShell cold-boots during AppX and Store inspection with a native Win32 registry fast-path (<1 ms) and depth-capped Temp cache scans, making app launch and refreshes up to 5x faster.",
                L"Added direct Edit Custom AV List buttons on the Bloatware AV Remover card, Settings, and Command Palette (Ctrl+K) that auto-create and open custom_av_names.txt in Notepad, plus hover tooltips for all new v3.8.5-v3.9.0 buttons.",
                L"Hardened OptimizerEngine (auto-snapshot on single tweak apply, hardware guards in Apply Category, smart Revert All that skips untouched defaults), tuned AC Min Processor State to 10% for micro-stutter stability, and enabled MSVC Release LTCG optimization."
            }
        },
        {
            L"v3.8.9",
            L"Troubleshooter Reliability Fixes, Expanded AV Detector & Safe Mode 360 Launcher",
            {
                L"Patched 6 Troubleshooter bugs: Explorer and OneDrive now relaunch non-elevated via shell token duplication, Defender reset clears all 8 policies with resolved System32 paths, Mouse reset writes stock SmoothMouseX/YCurve binaries, DISM starts wuauserv/BITS and guards CBS timeout locks, and GPU reset clears legacy EnablePreemption.",
                L"Expanded Bloatware AV detector with 20+ additional third-party AV/cleaner names (Avira, Kaspersky, Bitdefender, Webroot, Trend Micro, Panda, Comodo, IObit, CCleaner, Driver Booster, etc.) plus user-editable %ProgramData%\\FuckWindowsBai\\custom_av_names.txt support.",
                L"Enhanced 360 Self-Protection fallback to generate a 1-click run_360_safemode_cleanup.bat launcher alongside remove_360_safemode.ps1."
            }
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
