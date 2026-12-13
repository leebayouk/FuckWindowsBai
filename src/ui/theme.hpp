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

// Sharp Dark Slate UI surfaces & readable typography
inline const D2D1_COLOR_F kBg           = hex(0x0A0D12);
inline const D2D1_COLOR_F kRail         = hex(0x0E1219);
inline const D2D1_COLOR_F kCard         = hex(0x141A24);
inline const D2D1_COLOR_F kCardHover    = hex(0x1B2331);
inline const D2D1_COLOR_F kBtnPrimary   = hex(0x202A3A);
inline const D2D1_COLOR_F kBtnPressed   = hex(0x0F141D);
inline const D2D1_COLOR_F kBorder       = hex(0x232C3B);
inline const D2D1_COLOR_F kBorderStrong = hex(0x475569);
inline const D2D1_COLOR_F kTopHighlight = hex(0xFFFFFF, 0.045f);
inline const D2D1_COLOR_F kText         = hex(0xF1F5F9);
inline const D2D1_COLOR_F kMuted        = hex(0x94A3B8);
inline const D2D1_COLOR_F kSubtleText   = hex(0xCBD5E1);

// Active accent colors (customizable via Accent Color Presets, default: Emerald)
inline D2D1_COLOR_F kGreen              = hex(0x22C55E);
inline D2D1_COLOR_F kGreenSolid         = hex(0x16A34A);
inline D2D1_COLOR_F kGreenBg            = hex(0x0F261A);
inline D2D1_COLOR_F kGreenHover         = hex(0x163826);

// Semantic warning & error colors
inline const D2D1_COLOR_F kAmber        = hex(0xF59E0B);
inline const D2D1_COLOR_F kAmberBg      = hex(0x241B0F);
inline const D2D1_COLOR_F kRed          = hex(0xEF4444);
inline const D2D1_COLOR_F kRedBg        = hex(0x261316);

inline const wchar_t* accent_preset_name(int idx) {
    switch (idx) {
        case 1: return L"Steel Blue";
        case 2: return L"Amber";
        case 3: return L"Monochrome";
        default: return L"Emerald";
    }
}

inline void apply_accent_preset(int idx) {
    switch (idx) {
        case 1: // Steel Blue
            kGreen      = hex(0x38BDF8);
            kGreenSolid = hex(0x0284C7);
            kGreenBg    = hex(0x0E2233);
            kGreenHover = hex(0x15334C);
            break;
        case 2: // Amber
            kGreen      = hex(0xF59E0B);
            kGreenSolid = hex(0xD97706);
            kGreenBg    = hex(0x241B0F);
            kGreenHover = hex(0x332613);
            break;
        case 3: // Monochrome
            kGreen      = hex(0xE2E8F0);
            kGreenSolid = hex(0xCBD5E1);
            kGreenBg    = hex(0x1D2431);
            kGreenHover = hex(0x293244);
            break;
        default: // Emerald
            kGreen      = hex(0x22C55E);
            kGreenSolid = hex(0x16A34A);
            kGreenBg    = hex(0x0F261A);
            kGreenHover = hex(0x163826);
            break;
    }
}

} // namespace maxopt::theme
