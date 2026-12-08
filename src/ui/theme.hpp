#pragma once
#include <d2d1.h>

namespace maxopt::theme {

inline D2D1_COLOR_F hex(UINT32 rgb, float alpha = 1.0f) {
    return D2D1::ColorF(
        ((rgb >> 16) & 0xFF) / 255.0f,
        ((rgb >> 8) & 0xFF) / 255.0f,
        (rgb & 0xFF) / 255.0f,
        alpha);
}

inline const D2D1_COLOR_F kBg        = hex(0x0E1117);
inline const D2D1_COLOR_F kRail      = hex(0x131720);
inline const D2D1_COLOR_F kCard      = hex(0x181D27);
inline const D2D1_COLOR_F kCardHover = hex(0x1E2431);
inline const D2D1_COLOR_F kBorder    = hex(0x283040);
inline const D2D1_COLOR_F kAccent    = hex(0x3B82F6);
inline const D2D1_COLOR_F kAccentHot = hex(0x2563EB);
inline const D2D1_COLOR_F kGreen     = hex(0x22C55E);
inline const D2D1_COLOR_F kAmber     = hex(0xF59E0B);
inline const D2D1_COLOR_F kRed       = hex(0xEF4444);
inline const D2D1_COLOR_F kText      = hex(0xE6EDF3);
inline const D2D1_COLOR_F kMuted     = hex(0x8B949E);

} // namespace maxopt::theme
