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
            L"v2.5.0",
            L"5-Tab Navigation, Daily Apps Debloat, Access-Denied Fix & What's New",
            {
                L"Redesigned into a clean 5-tab rail with sub-tabs, per-category Apply/Revert, Ctrl+F global search, Ctrl+1-5 shortcuts, and Changed/Reboot audit filters.",
                L"Added Daily Apps tab (Discord, Steam, Chrome/Brave/Edge, Spotify, Riot/Epic clean exit, and Daily App Cache Cleaner) plus What's New modal.",
                L"Fixed Access Denied on locked services via 3-stage SCM + registry ownership elevation, and upgraded '?' modals into scrollable 4-section guides."
            }
        },
        {
            L"v2.4.0",
            L"Live GPU Auto-Filtering, Expanded NVIDIA/AMD & Ultra Process Strip",
            {
                L"Live PCI GPU detection shows only NVIDIA tweaks on NVIDIA rigs and only AMD tweaks on AMD rigs.",
                L"Added NVIDIA PowerMizer Max Perf / VRAM Refresh / Mid-Preemption Off and AMD Deep Sleep / ASPM / Large Pages / Tessellation.",
                L"Added Ultra Custom-OS Process Strip (12 per-user templates + active instances + 22 idle daemons), CPU Boost Ramp, AFD/NDU, NVMe Sleep Off & Visual Preset."
            }
        },
        {
            L"v2.3.0",
            L"Destroyer UI Redesign, Bigger Typography & Deep Telemetry Strip",
            {
                L"Upgraded left-rail Windows Destroyer brand card (80x80 emblem, bold 19.5pt title) and scaled up all DirectWrite fonts.",
                L"Reorganized navigation into gaming-first groups with dashboard progress bar and color-coded card status accents.",
                L"Added ETW AutoLoggers & WER strip, Windows Ads/Spotlight privacy strip, Multi-Core RSS, and 16 GB+ Memory Compression Off."
            }
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
