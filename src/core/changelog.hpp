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
            L"v4.0.0",
            L"Stability, Bug-Fix & Optimization Milestone (Zero False-Partial, Safe Overrides & Physical NIC Filter)",
            {
                L"Fixed 4 false-Partial inspect bugs (WinResponsiveness, CpuPowerDeep, MMCSS, StorageTrim), removed OS-wide PowerThrottlingOff=1 from Kernel I/O so EcoQoS Game Booster works cleanly, stopped MemoryCompression from false-marking on error, preserved DC battery defaults in PowerPlan, and added Balanced revert fallback.",
                L"Added warning confirmation modals before disabling protected System/AC Startup items or uninstalling Protected AppX packages (with exit-code checks, OS image preservation, and REG_BINARY StartupApproved snapshots), plus BattlEye detection and live battery sync.",
                L"Centralized active physical NIC enumeration (skipping Hyper-V, WSL, VMware, WireGuard, Tailscale & WARP virtual adapters), guarded WM_TIMER to eliminate UI-thread stalls during scrolling/animations, tightened Settings & Monitor widths, and updated README + v4.0.0 preview."
            }
        },
        {
            L"v3.9.7",
            L"Deep Polish Pass: Tooltip Dwell, True EcoQoS Restore, Live Game Boost & Code Hygiene",
            {
                L"Added a 380ms dwell delay and smooth fade-in to hover tooltips so moving across cards never flashes popups over neighboring bars, and removed duplicate Edge BackgroundModeEnabled ownership between Daily Apps and Visual/Edge tweaks.",
                L"Fixed EcoQoS Restore to pass 0/0 ControlMask/StateMask (returning apps to OS-managed QoS heuristics), pruned exited PIDs from the active throttled counter, and upgraded Boost Game to also elevate already-running game processes to High + HighQoS.",
                L"Centralized ProgramData path resolution in win_raii.hpp, added RAII ICMP handle guards, validated GetTempPathW/GetModuleFileNameW in AutoUpdater, removed mutable-literal shutdown cast, and synced README to 70 modules / 32 repairs."
            }
        },
        {
            L"v3.9.6",
            L"Boost-Only Per-Game Action (No Auto-Launch)",
            {
                L"Changed Per-Game Optimizer's Boost & Launch button to Boost Game: purges Standby RAM, flushes DNS, and EcoQoS-throttles background hogs while sparing the selected game without spawning its executable directly.",
                L"Removed unused direct-launch token code and shellapi include from game_scanner.cpp so games can be launched cleanly via Steam, Riot Client, or your preferred launcher.",
                L"Updated Per-Game Optimizer header subtitle and button hover tooltip to reflect boost-only behavior."
            }
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
