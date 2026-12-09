#pragma once

#include "core/pure_logic.hpp"
#include "ui/theme.hpp"
#include <d2d1_1.h>
#include <cstdint>

namespace maxopt::ui_detail {

inline constexpr UINT WM_APP_REFRESH = WM_APP + 1;
inline constexpr UINT WM_APP_EXIT_FOR_UPDATE = WM_APP + 2;
inline constexpr UINT WM_APP_TRAY = WM_APP + 3;

inline constexpr UINT_PTR kHealthTimerId = 2;
inline constexpr UINT kHealthIntervalMs = 2000;

inline constexpr UINT kTrayCmdOpen = 3001;
inline constexpr UINT kTrayCmdPurge = 3002;
inline constexpr UINT kTrayCmdBooster = 3003;
inline constexpr UINT kTrayCmdAutoPurge = 3004;
inline constexpr UINT kTrayCmdExit = 3005;

inline constexpr DWORD kDwmUseImmersiveDarkMode = 20;
inline constexpr DWORD kDwmWindowCornerPreference = 33;
inline constexpr DWORD kDwmCornerRound = 2;

inline constexpr float kTitleH = 54.0f;
inline constexpr float kRailW  = 256.0f;
inline constexpr float kFooterH = 38.0f;
inline constexpr float kRebootH = 34.0f;
inline constexpr float kMinWinW = 1040.0f;
inline constexpr float kMinWinH = 620.0f;

inline constexpr int kNavCount    = 4;
inline constexpr int kNavPerf     = 0;
inline constexpr int kNavDebloat  = 1;
inline constexpr int kNavTools    = 2;
inline constexpr int kNavProfiles = 3;

inline constexpr const wchar_t* kNavLabels[kNavCount] = {
    L"Performance",
    L"Debloat",
    L"Live Tools",
    L"Profiles & Backups"
};

inline constexpr const wchar_t* kPerfSubLabels[4] = {
    L"CPU & Kernel",
    L"GPU & Input",
    L"Network",
    L"Memory & Storage"
};

inline constexpr const wchar_t* kDebloatSubLabels[4] = {
    L"MS Apps & Shell",
    L"Services & Tasks",
    L"Defender & Updates",
    L"Daily Apps"
};

inline constexpr const wchar_t* kToolsSubLabels[6] = {
    L"Startup",
    L"AppX",
    L"Tasks",
    L"Repairs",
    L"Profiles",
    L"Monitor"
};

struct PingPreset {
    const wchar_t* label;
    const wchar_t* host;
};

inline constexpr PingPreset kPingPresets[4] = {
    {L"Singapore",  L"45.32.100.168"},
    {L"Tokyo",      L"108.61.201.151"},
    {L"Cloudflare", L"1.1.1.1"},
    {L"Google",     L"8.8.8.8"}
};

inline constexpr const wchar_t* kFilterLabels[5] = {
    L"All", L"Changed", L"Default", L"Reboot", L"Optional"
};

inline bool pt_in_rect(D2D1_POINT_2F p, const D2D1_RECT_F& r) {
    return p.x >= r.left && p.x <= r.right && p.y >= r.top && p.y <= r.bottom;
}

inline uint64_t make_hit_key(int kind, int param) {
    return (static_cast<uint64_t>(static_cast<uint32_t>(kind)) << 32) |
           static_cast<uint64_t>(static_cast<uint32_t>(param));
}

inline D2D1_COLOR_F lerp_color(D2D1_COLOR_F a, D2D1_COLOR_F b, float t) {
    return D2D1::ColorF(
        logic::lerp_float(a.r, b.r, t),
        logic::lerp_float(a.g, b.g, t),
        logic::lerp_float(a.b, b.b, t),
        logic::lerp_float(a.a, b.a, t));
}

} // namespace maxopt::ui_detail
