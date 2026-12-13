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
            L"v3.1.0",
            L"Tactical Sharp HUD UI Redesign & Tactile Fix Animations",
            {
                L"Unified the entire app into a sharp-cornered Dark Slate tactical HUD (zero rounded corners, DWM square frame, corner micro-brackets, subtle top bevels).",
                L"Added tactile button press depth, expanding click pulses, active card laser scanners, completion light-sweeps, animated vector checkmarks, and FIXED repair badges.",
                L"Added silky 145ms cubic-eased tab glide transitions, smoother 60-240Hz scroll inertia, progress bar batch shimmer, and upgraded tactical toasts & modals."
            }
        },
        {
            L"v3.0.2",
            L"Fix Access Denied on SYSTEM-Protected Scheduled Tasks",
            {
                L"Added an automatic NT AUTHORITY\\SYSTEM one-shot helper fallback in Task Manager when direct COM put_Enabled returns Access Denied.",
                L"Fixes disabling/enabling UpdateOrchestrator tasks (Report policies, Schedule Scan, Schedule Scan Static Task, USO_UxBroker, etc.).",
                L"Wired the same SYSTEM fallback into Windows Update Disabler so UpdateOrchestrator tasks toggle cleanly without Access Denied."
            }
        },
        {
            L"v3.0.1",
            L"Fix Windows Settings -> Devices Crash & Protected Device Services",
            {
                L"Fixed Ultra Custom-OS Process Strip disabling DevicesFlowUserSvc, CDPSvc/CDPUserSvc, and ConsentUxUserSvc which caused Settings -> Devices to close immediately.",
                L"Added DevicesFlowUserSvc, CDPUserSvc, ConsentUxUserSvc, CDPSvc, DeviceAssociationService, and DsmSvc to the permanent service protection list.",
                L"Added Troubleshooter Repair #31 to restore Settings -> Devices services, clear visibility blocks, and re-register Windows Settings."
            }
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
