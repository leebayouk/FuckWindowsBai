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
            L"v2.5.1",
            L"Troubleshooter, Snip & Sketch / Discord Fixes & Hover Tooltips",
            {
                L"Added Live Tools -> Troubleshooter with 9 one-click repairs (Snip & Sketch, Discord/Spotify/Steam clips, Store, Explorer, Audio, Network, Updates, Printer/BT, DISM+SFC) and System Restore shortcut.",
                L"Protected Snip & Sketch (Win+Shift+S / CaptureService) and Clipboard History (cbdhsvc), and kept Discord Hardware Acceleration ON so clips play smoothly.",
                L"Added floating hover tooltips across controls/tabs, renamed Procs pill to Processes, and updated GitHub Actions to Node 24."
            }
        },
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
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
