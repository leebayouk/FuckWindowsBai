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

inline const D2D1_COLOR_F kBg        = hex(0x0B0F17);
inline const D2D1_COLOR_F kRail      = hex(0x101520);
inline const D2D1_COLOR_F kCard      = hex(0x151B27);
inline const D2D1_COLOR_F kCardHover = hex(0x1C2434);
inline const D2D1_COLOR_F kBorder    = hex(0x263144);
inline const D2D1_COLOR_F kAccent    = hex(0x3B82F6);
inline const D2D1_COLOR_F kCyan      = hex(0x38BDF8);
inline const D2D1_COLOR_F kEmber     = hex(0xF97316);
inline const D2D1_COLOR_F kGreen     = hex(0x22C55E);
inline const D2D1_COLOR_F kAmber     = hex(0xF59E0B);
inline const D2D1_COLOR_F kRed       = hex(0xEF4444);
inline const D2D1_COLOR_F kText      = hex(0xF1F5F9);
inline const D2D1_COLOR_F kMuted     = hex(0x94A3B8);

} // namespace maxopt::theme
