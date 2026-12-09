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
            L"v2.5.5",
            L"Dark Slate UI Redesign, VALORANT VAN -81 Fix & Bundled Preview",
            {
                L"Redesigned UI into Dark Slate layout: emerald Vanguard-Safe badge, sidebar toggle switches & profile buttons, underline sub-tabs, live hardware telemetry strip, and horizontal card action rows.",
                L"Upgraded Troubleshooter #14 to full VALORANT VAN -81 recovery (vgc=Automatic, vgk=System, Firewall/Defender rules, Windows Time resync, DNS flush, BCD/mitigations reset).",
                L"Protected W32Time & Winmgmt services, added Riot Vanguard folder to Defender exclusions, and bundled assets/preview.png for the GitHub README."
            }
        },
        {
            L"v2.5.4",
            L"Green Applied Indicators, Polished README & Preview Showcase",
            {
                L"Updated all applied states (tweak cards, badges, buttons, category apply, Safe Preset bar, and live toggles) to clear green indicators.",
                L"Refreshed GitHub README presentation with feature tables, quick-start guide, keyboard shortcuts, and UI preview.",
                L"Retains all v2.5.3 rate-limit-free updater, grayscale text smoothing, z-order, thread-safety, and Win32 fixes."
            }
        },
        {
            L"v2.5.3",
            L"Rate-Limit-Free Updater, Calm Monochrome UI & Stability Fixes",
            {
                L"Added GitHub /releases/latest redirect fallback when api.github.com hits HTTP 403/429 rate limits, and fixed HTTP errors showing as red ERROR toasts.",
                L"Redesigned UI with smooth grayscale text antialiasing and a calm monochrome slate palette reserving amber/red strictly for warnings and errors.",
                L"Fixed search clear 'x' and toast click z-order, Esc filter reset, update overlay input lock, thread-safe live scans, REG_EXPAND_SZ backups, and driver labels."
            }
        }
    }};

    size_t n = std::min(max_count, kEntries.size());
    return std::vector<ChangelogEntry>(kEntries.begin(), kEntries.begin() + static_cast<ptrdiff_t>(n));
}

} // namespace maxopt::logic
