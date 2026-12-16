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
            L"v3.8.5",
            L"REG_BINARY Snapshots, Custom Profiles, Expanded Per-Game Optimizer & CLI Recovery",
            {
                L"Added REG_BINARY backup and restore to SnapshotManager (wired into AMD ShaderCache, Audio idle power, and IRQ affinity masks), single-instance window focus on duplicate launch, and the --revert-all CLI recovery flag.",
                L"Expanded Per-Game Optimizer with Source 2 (game\\bin\\win64) and bin\\x64 scanning, GOG & Xbox library support, persistent Custom .exe picker, and per-game Disable Fullscreen Optimizations toggles.",
                L"Added portable JSON tweak profile Export/Import, pre-clean GPU shader cache size previews in Monitor, and aligned the header RAM tier badge (8 GB / 16 GB / 32 GB+)."
            }
        },
        {
            L"v3.8.4",
            L"CPU Boost Headroom, RSS-Safe IRQ Affinity, Safe HID Queues & Timeouts",
            {
                L"Updated FuckWindowsBai Power Plan to keep AC minimum processor state at 5% (with core parking still off) for better single-core boost headroom, and removed NICs from Interrupt Affinity pinning so Multi-Core RSS stays intact (excluded irq_cpu_affinity from Balanced Preset).",
                L"Stopped InputLatencyTweak from shrinking mouse/keyboard HID ring buffers to 20 (preventing dropped packets on 1000Hz+ mice) and raised WinResponsivenessTweak timeouts safely (removed AutoEndTasks=1, HungAppTimeout=2500, WaitToKill=5000).",
                L"Removed duplicate DisableAIDataAnalysis ownership from ShellDebloatTweak and added dota2.exe to the default GamePriorityIfeoTweak preset."
            }
        },
        {
            L"v3.8.3",
            L"Services, Memory & Network Safety Fixes for Balanced & Daily Use",
            {
                L"Excluded Custom-OS Process Strip, Svchost Consolidation, and Windows Search from 1-Click Balanced Optimization, and added hardware HDD detection to auto-skip SysMain and Storage I/O on mechanical drives.",
                L"Raised the Memory Compression safety threshold to 24 GB+ (32 GB-class rigs), skipped Kernel I/O on low-RAM systems, and removed the duplicate HiberbootEnabled key from Kernel I/O.",
                L"Defaulted TCP Congestion Control to stable CUBIC instead of BBR2 for VPN and download consistency, and preserved NIC Interrupt Moderation and Flow Control in Active NIC Tuning."
            }
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
