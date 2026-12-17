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
            L"v3.8.7",
            L"OS-Corruption Hardening Audit & Anti-Lag Desktop Optimizations",
            {
                L"Blocked TrustedInstaller ACL takeover on protected services, removed WinRT ActivatableClassId tampering from Process Strip, stopped StoreGamingRemoveTweak from deprovisioning Store from the OS image, and removed NtfsMemoryUsage=2 paged-pool risk.",
                L"Protected active installers/Windows Updates by skipping Temp files modified within the last 60 minutes, enforced runtime is_protected_appx_package() filtering, and removed LetAppsRunInBackground=2 force-deny so Snip & Sketch notifications never break.",
                L"Added anti-lag desktop optimizations: disables slow File Explorer Folder Type Auto-Discovery (FolderType=NotSpecified), sets MouseHoverTime=10ms & ExtendedUIHoverTime=100ms, disables BingSearchEnabled/CortanaConsent Start Menu lag, and turns off client-area UI animations."
            }
        },
        {
            L"v3.8.6",
            L"Boot-Loop & Windows Logo Freeze Prevention Audit",
            {
                L"Filtered PCIe MSI Mode to skip legacy USB EHCI/OHCI/UHCI controllers and Microsoft Basic Display adapters, and excluded msi_mode, nvidia_gpu_tune, and nvidia_driver_latency from 1-Click Balanced Optimization.",
                L"Removed undocumented SerializeTimerExpiration=0 from TimerLatencyTweak and global WDDM EnablePreemption=0 from NvidiaDeepDriverTweak to eliminate boot-logo hangs and post-boot black screens (revert still cleans legacy keys).",
                L"Skipped bcd_dynamic_tick on battery laptops and hardened is_protected_service_name() with 15 additional boot-critical Windows services (LSM, SamSs, ProfSvc, Power, BrokerInfrastructure, StateRepository, etc.)."
            }
        },
        {
            L"v3.8.5",
            L"REG_BINARY Snapshots, Custom Profiles, Expanded Per-Game Optimizer & CLI Recovery",
            {
                L"Added REG_BINARY backup and restore to SnapshotManager (wired into AMD ShaderCache, Audio idle power, and IRQ affinity masks), single-instance window focus on duplicate launch, and the --revert-all CLI recovery flag.",
                L"Expanded Per-Game Optimizer with Source 2 (game\\bin\\win64) and bin\\x64 scanning, GOG & Xbox library support, persistent Custom .exe picker, and per-game Disable Fullscreen Optimizations toggles.",
                L"Added portable JSON tweak profile Export/Import, pre-clean GPU shader cache size previews in Monitor, and aligned the header RAM tier badge (8 GB / 16 GB / 32 GB+)."
            }
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
