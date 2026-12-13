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
        },
        {
            L"v3.0.0",
            L"Final Polish Release - Performance, UI & Stability Pass",
            {
                L"Eliminated double-VSync animation frames on hover, fixed borderless maximize clipping, and added batched baseline writes for faster presets.",
                L"Fixed modal contrast bugs (Log path, About subtitle, What's New badges & card spacing), Restart button hover contrast, and Ctrl+F focus.",
                L"Finalized one-time-run architecture: 62 optimization modules, 31 repairs, Monitor tab, Drift Auto-Reapply (--reapply-drifted), and tactical HUD."
            }
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
