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

// Minimalist Dark Slate UI surfaces with clean dark-mode elevation stepping
inline const D2D1_COLOR_F kBg            = hex(0x0E1217);
inline const D2D1_COLOR_F kRail          = hex(0x12171E);
inline const D2D1_COLOR_F kCard          = hex(0x161D26);
inline const D2D1_COLOR_F kCardHover     = hex(0x1C2531);
inline const D2D1_COLOR_F kElevated      = hex(0x1B2330);
inline const D2D1_COLOR_F kElevatedHover = hex(0x232E3E);
inline const D2D1_COLOR_F kToggleOffBg   = hex(0x232D3B);
inline const D2D1_COLOR_F kBtnPrimary    = hex(0x1F2937);
inline const D2D1_COLOR_F kBtnPressed    = hex(0x10161E);
inline const D2D1_COLOR_F kBorder        = hex(0x232D3B);
inline const D2D1_COLOR_F kBorderStrong  = hex(0x364458);
inline const D2D1_COLOR_F kHairline      = hex(0xFFFFFF, 0.08f);
inline const D2D1_COLOR_F kTopHighlight  = hex(0xFFFFFF, 0.05f);
inline const D2D1_COLOR_F kText          = hex(0xF1F5F9);
inline const D2D1_COLOR_F kMuted         = hex(0x8B9BB0);
inline const D2D1_COLOR_F kSubtleText    = hex(0xCBD5E1);

// Active accent colors (customizable via Accent Color Presets, default: Emerald)
inline D2D1_COLOR_F kGreen               = hex(0x10B981);
inline D2D1_COLOR_F kGreenSolid          = hex(0x14B87E);
inline D2D1_COLOR_F kGreenSolidHover     = hex(0x1AD08E);
inline D2D1_COLOR_F kGreenBg             = hex(0x102822);
inline D2D1_COLOR_F kGreenHover          = hex(0x16382E);

// Semantic warning & error colors
inline const D2D1_COLOR_F kAmber         = hex(0xF59E0B);
inline const D2D1_COLOR_F kAmberBg       = hex(0x251C10);
inline const D2D1_COLOR_F kRed           = hex(0xEF4444);
inline const D2D1_COLOR_F kRedBg         = hex(0x281417);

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
            kGreen           = hex(0x38BDF8);
            kGreenSolid      = hex(0x0284C7);
            kGreenSolidHover = hex(0x0EA5E9);
            kGreenBg         = hex(0x0E2233);
            kGreenHover      = hex(0x15334C);
            break;
        case 2: // Amber
            kGreen           = hex(0xF59E0B);
            kGreenSolid      = hex(0xD97706);
            kGreenSolidHover = hex(0xF59E0B);
            kGreenBg         = hex(0x251C10);
            kGreenHover      = hex(0x342714);
            break;
        case 3: // Monochrome
            kGreen           = hex(0xE2E8F0);
            kGreenSolid      = hex(0x334155);
            kGreenSolidHover = hex(0x475569);
            kGreenBg         = hex(0x1D2431);
            kGreenHover      = hex(0x293244);
            break;
        default: // Emerald
            kGreen           = hex(0x10B981);
            kGreenSolid      = hex(0x14B87E);
            kGreenSolidHover = hex(0x1AD08E);
            kGreenBg         = hex(0x102822);
            kGreenHover      = hex(0x16382E);
            break;
    }
}

} // namespace maxopt::theme
