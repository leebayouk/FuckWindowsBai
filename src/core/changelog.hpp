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
            L"v3.9.4",
            L"Active Game Booster (PUBG Boost & Launch, EcoQoS Throttler & Defender Exclusions)",
            {
                L"Upgraded Per-Game Optimizer to 2-row cards with 1-click Boost & Launch (Standby RAM purge + DNS flush + EcoQoS background throttle + non-elevated launch) and per-game Windows Defender folder exclusion toggles.",
                L"Added 1-click EcoQoS Background Throttler & Restore Priorities controls on Home, Monitor, and Ctrl+K (sparing Discord, IDM, audio, and anti-cheats), and protected EasyAntiCheat_EOS.exe in process guards.",
                L"Expanded GamePriorityIfeoTweak with PUBG (TslGame.exe), cod.exe, and RainbowSix.exe plus IoPriority=3, extended shader/crash cleaner to PUBG & Unreal Engine crash folders with depth/symlink safety, and widened Monitor process info columns."
            }
        },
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
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
