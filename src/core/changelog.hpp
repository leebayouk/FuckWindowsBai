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
        },
        {
            L"v3.8.8",
            L"Bloatware Antivirus Uninstaller (360 Total Security, McAfee, Avast, AVG & Norton)",
            {
                L"Added BloatwareAvRemoverTweak (bloatware_av_remove) under Apps & Debloat to detect and cleanly uninstall resource-heavy third-party AVs like 360 Total Security, McAfee, Norton, Avast, AVG, ByteFence, RAV, Segurazo, and TotalAV.",
                L"Runs vendor uninstallers first so kernel minifilter drivers unload safely without BSODs, converts MSI /I strings to silent /X /qn /norestart, cleans leftover startup keys/folders, and restores Windows Defender readiness.",
                L"If 360 Self-Protection locks remaining files, automatically generates a Safe Mode cleanup script (%ProgramData%\\FuckWindowsBai\\remove_360_safemode.ps1) instead of risking driver corruption."
            }
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
