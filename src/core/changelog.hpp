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
            L"v3.9.6",
            L"Boost-Only Per-Game Action (No Auto-Launch)",
            {
                L"Changed Per-Game Optimizer's Boost & Launch button to Boost Game: purges Standby RAM, flushes DNS, and EcoQoS-throttles background hogs while sparing the selected game without spawning its executable directly.",
                L"Removed unused direct-launch token code and shellapi include from game_scanner.cpp so games can be launched cleanly via Steam, Riot Client, or your preferred launcher.",
                L"Updated Per-Game Optimizer header subtitle and button hover tooltip to reflect boost-only behavior."
            }
        },
        {
            L"v3.9.5",
            L"Full-App Text Alignment, Vertical Centering & Clipping Audit Fix",
            {
                L"Added dedicated vertically centered, ellipsis-trimmed single-line DirectWrite formats (font_body_mid_ and font_small_mid_) across every status bar, search input, sidebar label, process row, footer, and modal header.",
                L"Fixed the Home Live Game Booster strip clipping by splitting it into a clean 58px title + subtitle layout aligned with the Throttle Hogs and Restore Prio buttons.",
                L"Expanded Startup Manager and Troubleshooter banners to 72px and Troubleshooter repair cards to 112px so 2-line descriptions and repair details never clip at the bottom."
            }
        },
        {
            L"v3.9.4",
            L"Active Game Booster (PUBG Boost, EcoQoS Throttler & Defender Exclusions)",
            {
                L"Upgraded Per-Game Optimizer to 2-row cards with 1-click per-game Boost (Standby RAM purge + DNS flush + EcoQoS background throttle) and per-game Windows Defender folder exclusion toggles.",
                L"Added 1-click EcoQoS Background Throttler & Restore Priorities controls on Home, Monitor, and Ctrl+K (sparing Discord, IDM, audio, and anti-cheats), and protected EasyAntiCheat_EOS.exe in process guards.",
                L"Expanded GamePriorityIfeoTweak with PUBG (TslGame.exe), cod.exe, and RainbowSix.exe plus IoPriority=3, extended shader/crash cleaner to PUBG & Unreal Engine crash folders with depth/symlink safety, and widened Monitor process info columns."
            }
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
