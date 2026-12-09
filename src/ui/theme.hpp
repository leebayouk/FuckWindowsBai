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

// Neutral dark slate surfaces & readable typography
inline const D2D1_COLOR_F kBg           = hex(0x0D1015);
inline const D2D1_COLOR_F kRail         = hex(0x11151C);
inline const D2D1_COLOR_F kCard         = hex(0x161B24);
inline const D2D1_COLOR_F kCardHover    = hex(0x1F2633);
inline const D2D1_COLOR_F kBtnPrimary   = hex(0x252D3D);
inline const D2D1_COLOR_F kBorder       = hex(0x272E3B);
inline const D2D1_COLOR_F kBorderStrong = hex(0x475569);
inline const D2D1_COLOR_F kText         = hex(0xEEF2F6);
inline const D2D1_COLOR_F kMuted        = hex(0x9BA6B5);
inline const D2D1_COLOR_F kSubtleText   = hex(0xC7D0DC);

// Semantic status colors (applied/active, warning, error)
inline const D2D1_COLOR_F kGreen        = hex(0x22C55E);
inline const D2D1_COLOR_F kGreenBg      = hex(0x132A1E);
inline const D2D1_COLOR_F kAmber        = hex(0xF59E0B);
inline const D2D1_COLOR_F kAmberBg      = hex(0x241C10);
inline const D2D1_COLOR_F kRed          = hex(0xEF4444);
inline const D2D1_COLOR_F kRedBg        = hex(0x271517);

} // namespace maxopt::theme
