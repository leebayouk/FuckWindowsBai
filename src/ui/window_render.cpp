#include "ui/window.hpp"
#include "ui/window_internal.hpp"
#include "core/pure_logic.hpp"
#include "core/version.hpp"

#include <algorithm>
#include <cmath>

namespace maxopt {
using namespace ui_detail;

void MainWindow::fill_rrect(D2D1_RECT_F r, float rad, D2D1_COLOR_F col) {
    brush_->SetColor(col);
    if (rad > 0.5f) {
        rt_->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), brush_.ptr);
    } else {
        rt_->FillRectangle(r, brush_.ptr);
    }
}

void MainWindow::draw_rrect(D2D1_RECT_F r, float rad, D2D1_COLOR_F col) {
    brush_->SetColor(col);
    D2D1_RECT_F inset{r.left + 0.5f, r.top + 0.5f, r.right - 0.5f, r.bottom - 0.5f};
    if (rad > 0.5f) {
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(inset, rad, rad), brush_.ptr, 1.0f);
    } else {
        rt_->DrawRectangle(inset, brush_.ptr, 1.0f);
    }
}

void MainWindow::draw_animated_checkmark(D2D1_POINT_2F center, float size, float progress, D2D1_COLOR_F col, float stroke) {
    auto seg = logic::compute_checkmark_segments(progress);
    if (seg.leg1 <= 0.01f) return;
    D2D1_POINT_2F p0{center.x - size * 0.44f, center.y + size * 0.02f};
    D2D1_POINT_2F p1{center.x - size * 0.12f, center.y + size * 0.36f};
    D2D1_POINT_2F p2{center.x + size * 0.46f, center.y - size * 0.34f};
    brush_->SetColor(col);
    D2D1_POINT_2F m1{logic::lerp_float(p0.x, p1.x, seg.leg1), logic::lerp_float(p0.y, p1.y, seg.leg1)};
    rt_->DrawLine(p0, m1, brush_.ptr, stroke);
    if (seg.leg2 > 0.01f) {
        D2D1_POINT_2F m2{logic::lerp_float(p1.x, p2.x, seg.leg2), logic::lerp_float(p1.y, p2.y, seg.leg2)};
        rt_->DrawLine(p1, m2, brush_.ptr, stroke);
    }
}

void MainWindow::draw_nav_icon(int icon_id, D2D1_POINT_2F c, D2D1_COLOR_F col) {
    brush_->SetColor(col);
    const float s = 1.4f;
    switch (icon_id) {
        case 0: { // Home (house)
            rt_->DrawLine({c.x - 6.5f, c.y - 0.5f}, {c.x, c.y - 6.5f}, brush_.ptr, s);
            rt_->DrawLine({c.x, c.y - 6.5f}, {c.x + 6.5f, c.y - 0.5f}, brush_.ptr, s);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect({c.x - 4.5f, c.y - 0.5f, c.x + 4.5f, c.y + 6.0f}, 1.0f, 1.0f), brush_.ptr, s);
            rt_->DrawLine({c.x - 1.5f, c.y + 6.0f}, {c.x - 1.5f, c.y + 2.2f}, brush_.ptr, s);
            rt_->DrawLine({c.x + 1.5f, c.y + 6.0f}, {c.x + 1.5f, c.y + 2.2f}, brush_.ptr, s);
            break;
        }
        case 1: { // Troubleshooter (wrench)
            rt_->DrawLine({c.x - 4.5f, c.y + 4.5f}, {c.x + 2.0f, c.y - 2.0f}, brush_.ptr, s + 0.3f);
            rt_->DrawEllipse(D2D1::Ellipse({c.x + 3.5f, c.y - 3.5f}, 3.0f, 3.0f), brush_.ptr, s);
            rt_->FillEllipse(D2D1::Ellipse({c.x - 4.5f, c.y + 4.5f}, 1.3f, 1.3f), brush_.ptr);
            break;
        }
        case 2: { // Restore (undo clock)
            rt_->DrawEllipse(D2D1::Ellipse(c, 5.8f, 5.8f), brush_.ptr, s);
            rt_->DrawLine({c.x, c.y - 3.2f}, {c.x, c.y + 0.4f}, brush_.ptr, s);
            rt_->DrawLine({c.x, c.y + 0.4f}, {c.x + 2.8f, c.y + 2.0f}, brush_.ptr, s);
            break;
        }
        case 3: { // Settings (gear)
            rt_->DrawEllipse(D2D1::Ellipse(c, 2.4f, 2.4f), brush_.ptr, s);
            rt_->DrawEllipse(D2D1::Ellipse(c, 5.2f, 5.2f), brush_.ptr, s);
            rt_->DrawLine({c.x, c.y - 7.0f}, {c.x, c.y - 5.2f}, brush_.ptr, s);
            rt_->DrawLine({c.x, c.y + 5.2f}, {c.x, c.y + 7.0f}, brush_.ptr, s);
            rt_->DrawLine({c.x - 7.0f, c.y}, {c.x - 5.2f, c.y}, brush_.ptr, s);
            rt_->DrawLine({c.x + 5.2f, c.y}, {c.x + 7.0f, c.y}, brush_.ptr, s);
            break;
        }
        case 4: { // Performance (bolt)
            rt_->DrawLine({c.x + 1.5f, c.y - 6.5f}, {c.x - 3.8f, c.y + 0.5f}, brush_.ptr, s);
            rt_->DrawLine({c.x - 3.8f, c.y + 0.5f}, {c.x + 0.8f, c.y + 0.5f}, brush_.ptr, s);
            rt_->DrawLine({c.x + 0.8f, c.y + 0.5f}, {c.x - 1.5f, c.y + 6.5f}, brush_.ptr, s);
            rt_->DrawLine({c.x - 1.5f, c.y + 6.5f}, {c.x + 4.0f, c.y - 0.8f}, brush_.ptr, s);
            break;
        }
        case 5: { // Debloat / Shield
            rt_->DrawLine({c.x, c.y - 6.5f}, {c.x + 5.5f, c.y - 4.0f}, brush_.ptr, s);
            rt_->DrawLine({c.x + 5.5f, c.y - 4.0f}, {c.x + 4.8f, c.y + 2.0f}, brush_.ptr, s);
            rt_->DrawLine({c.x + 4.8f, c.y + 2.0f}, {c.x, c.y + 6.5f}, brush_.ptr, s);
            rt_->DrawLine({c.x, c.y + 6.5f}, {c.x - 4.8f, c.y + 2.0f}, brush_.ptr, s);
            rt_->DrawLine({c.x - 4.8f, c.y + 2.0f}, {c.x - 5.5f, c.y - 4.0f}, brush_.ptr, s);
            rt_->DrawLine({c.x - 5.5f, c.y - 4.0f}, {c.x, c.y - 6.5f}, brush_.ptr, s);
            break;
        }
        case 6: { // Game Boost (gamepad)
            rt_->DrawRoundedRectangle(D2D1::RoundedRect({c.x - 7.5f, c.y - 4.5f, c.x + 7.5f, c.y + 4.5f}, 3.5f, 3.5f), brush_.ptr, s);
            rt_->DrawLine({c.x - 4.8f, c.y}, {c.x - 1.6f, c.y}, brush_.ptr, s);
            rt_->DrawLine({c.x - 3.2f, c.y - 1.6f}, {c.x - 3.2f, c.y + 1.6f}, brush_.ptr, s);
            rt_->FillEllipse(D2D1::Ellipse({c.x + 2.5f, c.y + 1.0f}, 1.0f, 1.0f), brush_.ptr);
            rt_->FillEllipse(D2D1::Ellipse({c.x + 4.6f, c.y - 1.0f}, 1.0f, 1.0f), brush_.ptr);
            break;
        }
        case 7: { // Lag Reduction (globe)
            rt_->DrawEllipse(D2D1::Ellipse(c, 6.2f, 6.2f), brush_.ptr, s);
            rt_->DrawEllipse(D2D1::Ellipse(c, 2.8f, 6.2f), brush_.ptr, 1.1f);
            rt_->DrawLine({c.x - 6.0f, c.y}, {c.x + 6.0f, c.y}, brush_.ptr, 1.1f);
            break;
        }
        case 8: { // Cache Clean (sparkle/broom)
            rt_->DrawLine({c.x - 4.5f, c.y + 4.5f}, {c.x + 4.5f, c.y - 4.5f}, brush_.ptr, s);
            rt_->DrawLine({c.x - 5.5f, c.y + 1.5f}, {c.x - 1.5f, c.y + 5.5f}, brush_.ptr, s);
            rt_->DrawLine({c.x - 1.5f, c.y - 5.5f}, {c.x - 1.5f, c.y - 2.0f}, brush_.ptr, 1.1f);
            rt_->DrawLine({c.x - 3.2f, c.y - 3.8f}, {c.x + 0.2f, c.y - 3.8f}, brush_.ptr, 1.1f);
            break;
        }
        default: break;
    }
}

void MainWindow::draw_text(const std::wstring& txt, IDWriteTextFormat* fmt, D2D1_RECT_F r, D2D1_COLOR_F col) {
    brush_->SetColor(col);
    rt_->DrawTextW(txt.c_str(), static_cast<UINT32>(txt.size()), fmt, r, brush_.ptr, D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

void MainWindow::draw_btn(D2D1_RECT_F r, const std::wstring& label, D2D1_COLOR_F bg, D2D1_COLOR_F fg,
                          int kind, int param, bool modal_open, float bottom_bar_h, D2D1_SIZE_F sz, bool clip_to_view) {
    D2D1_RECT_F hit_r = r;
    if (clip_to_view) {
        auto clipped = logic::clip_rect_vertical({r.left, r.top, r.right, r.bottom}, kTitleH + 1.0f, sz.height - bottom_bar_h - 1.0f);
        if (!clipped) return;
        hit_r = {clipped->left, clipped->top, clipped->right, clipped->bottom};
    }
    bool hot = !modal_open && pt_in_rect(mouse_dip_, hit_r);
    uint64_t hkey = make_hit_key(kind, param);
    if (hot) hovered_hit_key_ = hkey;
    bool pressed = (!modal_open && hot && pressed_hit_key_ == hkey);
    float ht = 0.0f;
    if (auto it = hover_alphas_.find(hkey); it != hover_alphas_.end()) ht = it->second;
    else if (hot) ht = 0.25f;

    bool is_green = (fg.r == theme::kGreen.r && fg.g == theme::kGreen.g && fg.b == theme::kGreen.b);
    bool is_amber = (fg.r == theme::kAmber.r && fg.g == theme::kAmber.g && fg.b == theme::kAmber.b);
    bool is_red   = (fg.r == theme::kRed.r   && fg.g == theme::kRed.g   && fg.b == theme::kRed.b);
    D2D1_COLOR_F hover_bg = is_green ? theme::kGreenHover
                          : (is_amber ? theme::hex(0x332613)
                          : (is_red   ? theme::hex(0x3A171B) : theme::kCardHover));
    D2D1_COLOR_F base_border = is_green ? theme::kGreen
                             : (is_amber ? theme::kAmber
                             : (is_red   ? theme::kRed : theme::kBorder));
    D2D1_COLOR_F hover_border = is_green ? theme::kGreen
                              : (is_amber ? theme::kAmber
                              : (is_red   ? theme::kRed : theme::kBorderStrong));

    D2D1_RECT_F dr = pressed ? D2D1::RectF(r.left, r.top + 1.0f, r.right, r.bottom + 1.0f) : r;
    D2D1_COLOR_F fill_col = pressed ? lerp_color(bg, theme::kBtnPressed, 0.55f) : lerp_color(bg, hover_bg, ht);
    fill_rrect(dr, 7.0f, fill_col);
    draw_rrect(dr, 7.0f, lerp_color(base_border, hover_border, ht));
    draw_text(label, font_badge_.ptr, dr, fg);
    hits_.push_back({hit_r, kind, param});
}

void MainWindow::draw_app_logo(D2D1_RECT_F r) {
    if (logo_bmp_) {
        rt_->DrawBitmap(logo_bmp_.ptr, r, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        return;
    }
    float w = r.right - r.left;
    float h = r.bottom - r.top;
    float cx = r.left + w * 0.5f;
    float cy = r.top + h * 0.5f;
    D2D1_ELLIPSE ring = D2D1::Ellipse({cx, cy}, w * 0.48f, h * 0.48f);
    brush_->SetColor(theme::kBg);
    rt_->FillEllipse(ring, brush_.ptr);
    brush_->SetColor(theme::kBorderStrong);
    rt_->DrawEllipse(ring, brush_.ptr, 2.0f);
}

void MainWindow::draw_spotlight_border(D2D1_RECT_F r, float rad, float intensity) {
    if (!spotlight_brush_ || intensity <= 0.02f || mouse_dip_.x < 0.0f || mouse_dip_.y < 0.0f) return;
    spotlight_brush_->SetCenter(mouse_dip_);
    spotlight_brush_->SetOpacity(std::clamp(intensity, 0.0f, 1.0f));
    D2D1_RECT_F inset{r.left + 0.5f, r.top + 0.5f, r.right - 0.5f, r.bottom - 0.5f};
    rt_->DrawRoundedRectangle(D2D1::RoundedRect(inset, rad, rad), spotlight_brush_.ptr, 1.35f);
}

void MainWindow::draw_sparkline(D2D1_RECT_F r, const std::vector<float>& samples, D2D1_COLOR_F stroke_col,
                                float floor_min, float min_span) {
    fill_rrect(r, 6.0f, theme::kBg);
    draw_rrect(r, 6.0f, theme::kBorder);
    if (samples.size() < 2) {
        draw_text(L"Collecting live samples...", font_group_.ptr, {r.left + 8.0f, r.top, r.right - 8.0f, r.bottom}, theme::kMuted);
        return;
    }
    auto norm = logic::normalize_sparkline_samples(samples, floor_min, min_span);
    const float pad_x = 6.0f;
    const float pad_y = 5.0f;
    const float w = std::max(1.0f, (r.right - r.left) - pad_x * 2.0f);
    const float h = std::max(1.0f, (r.bottom - r.top) - pad_y * 2.0f);
    const float step_x = w / static_cast<float>(norm.size() - 1);

    // Subtle horizontal midline guide
    brush_->SetColor(theme::kHairline);
    float mid_y = r.top + (r.bottom - r.top) * 0.5f;
    rt_->DrawLine({r.left + pad_x, mid_y}, {r.right - pad_x, mid_y}, brush_.ptr, 0.75f);

    // Crisp vector polyline + latest sample dot
    brush_->SetColor(stroke_col);
    D2D1_POINT_2F prev{r.left + pad_x, r.bottom - pad_y - norm[0] * h};
    for (size_t i = 1; i < norm.size(); ++i) {
        D2D1_POINT_2F cur{r.left + pad_x + step_x * static_cast<float>(i), r.bottom - pad_y - norm[i] * h};
        rt_->DrawLine(prev, cur, brush_.ptr, 1.6f);
        prev = cur;
    }
    rt_->FillEllipse(D2D1::Ellipse(prev, 2.8f, 2.8f), brush_.ptr);
}

void MainWindow::draw_toggle_switch(D2D1_RECT_F r, float anim_t, bool hot, bool pressed, bool is_running) {
    const float t = std::clamp(anim_t, 0.0f, 1.0f);
    const float h = r.bottom - r.top;
    const float rad = h * 0.5f;
    D2D1_RECT_F dr = pressed ? D2D1::RectF(r.left, r.top + 0.8f, r.right, r.bottom + 0.8f) : r;

    D2D1_COLOR_F off_col = hot ? theme::kElevatedHover : theme::kToggleOffBg;
    D2D1_COLOR_F on_col  = hot ? theme::kGreenSolidHover : theme::kGreenSolid;
    D2D1_COLOR_F track_col = is_running ? theme::kAmberBg : lerp_color(off_col, on_col, t);
    D2D1_COLOR_F border_col = is_running
        ? theme::kAmber
        : lerp_color(hot ? theme::kBorderStrong : theme::kBorder, theme::kGreen, t);

    fill_rrect(dr, rad, track_col);
    draw_rrect(dr, rad, border_col);

    const float pad = 3.0f;
    const float knob_r = (h - pad * 2.0f) * 0.5f;
    const float x_off = dr.left + pad + knob_r;
    const float x_on  = dr.right - pad - knob_r;
    const float kx = logic::lerp_float(x_off, x_on, t);
    const float ky = (dr.top + dr.bottom) * 0.5f;

    // Subtle knob drop shadow + crisp white knob
    brush_->SetColor(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.28f));
    rt_->FillEllipse(D2D1::Ellipse({kx, ky + 1.0f}, knob_r, knob_r), brush_.ptr);
    brush_->SetColor(is_running ? theme::kAmber : theme::hex(0xF8FAFC));
    rt_->FillEllipse(D2D1::Ellipse({kx, ky}, knob_r, knob_r), brush_.ptr);
}

void MainWindow::render() {
    if (!ensure_render_target()) return;

    rt_->BeginDraw();
    rt_->Clear(theme::kBg);
    if (hits_.capacity() < 256) hits_.reserve(256);
    if (visible_tweak_indices_.capacity() < 80) visible_tweak_indices_.reserve(80);
    hits_.clear();
    visible_tweak_indices_.clear();
    hovered_hit_key_ = 0;
    hovered_card_idx_ = -1;

    const D2D1_SIZE_F sz = rt_->GetSize();
    const bool modal_open = (update_progress_.load() >= 0.0f || info_modal_idx_ >= 0 || confirm_modal_idx_ >= 0 || prot_confirm_kind_ != 0 || about_modal_open_ || log_modal_open_ || whats_new_modal_open_ || cmd_palette_open_);
    const float bottom_bar_h = kFooterH + (reboot_banner_visible_.load() ? kRebootH : 0.0f);

    // Full-width Minimalist Top Header Bar + Left Sidebar Surface
    brush_->SetColor(theme::kRail);
    rt_->FillRectangle(D2D1::RectF(0, 0, sz.width, kTitleH), brush_.ptr);
    rt_->FillRectangle(D2D1::RectF(0, kTitleH, kRailW, sz.height - kFooterH), brush_.ptr);
    rt_->FillRectangle(D2D1::RectF(0, sz.height - kFooterH, sz.width, sz.height), brush_.ptr);

    brush_->SetColor(theme::kBorder);
    rt_->DrawLine({0, kTitleH}, {sz.width, kTitleH}, brush_.ptr, 1.0f);
    rt_->DrawLine({kRailW, kTitleH}, {kRailW, sz.height - kFooterH}, brush_.ptr, 1.0f);
    rt_->DrawLine({0, sz.height - kFooterH}, {sz.width, sz.height - kFooterH}, brush_.ptr, 1.0f);

    auto draw_btn = [&](D2D1_RECT_F r, const std::wstring& label, D2D1_COLOR_F bg, D2D1_COLOR_F fg,
                        int kind, int param, bool clip_to_view = false) {
        this->draw_btn(r, label, bg, fg, kind, param, modal_open, bottom_bar_h, sz, clip_to_view);
    };

    // Header Left: Clean Shield Logo + FuckWindowsBai + Version + Subtitle
    D2D1_RECT_F brand_hit{14.0f, 10.0f, 184.0f, kTitleH - 8.0f};
    if (logo_bmp_) {
        draw_app_logo({16.0f, 15.0f, 44.0f, 43.0f});
    } else {
        draw_nav_icon(5, {30.0f, 29.0f}, theme::kSubtleText);
    }
    draw_text(L"FuckWindowsBai", font_brand_left_.ptr, {52.0f, 11.0f, 184.0f, 32.0f}, theme::kText);
    draw_text(L"One-Click PC Optimizer", font_group_.ptr, {52.0f, 32.0f, 210.0f, 48.0f}, theme::kMuted);
    hits_.push_back({brand_hit, 11, 0});

    D2D1_RECT_F ver_rc{186.0f, 11.0f, 244.0f, 32.0f};
    bool ver_hot = !modal_open && pt_in_rect(mouse_dip_, ver_rc);
    draw_text(std::wstring(L"v") + kAppVersion, font_badge_.ptr, ver_rc, ver_hot ? theme::kText : theme::kMuted);
    hits_.push_back({ver_rc, 36, 0});

    UpdateInfo uinfo;
    {
        std::lock_guard lock(ui_mtx_);
        uinfo = update_info_;
    }

    // Header Right: Clean Minimalist Window Controls (-, [], X)
    float right_x = sz.width - 14.0f;
    auto draw_win_ctrl = [&](D2D1_RECT_F rc, int kind, bool is_close) {
        bool hot = !modal_open && pt_in_rect(mouse_dip_, rc);
        uint64_t hk = make_hit_key(kind, 0);
        if (hot) hovered_hit_key_ = hk;
        float ht = 0.0f;
        if (auto it = hover_alphas_.find(hk); it != hover_alphas_.end()) ht = it->second;
        else if (hot) ht = 0.25f;
        if (ht > 0.01f) {
            fill_rrect(rc, 6.0f, lerp_color(theme::kRail, is_close ? theme::kRedBg : theme::kCardHover, ht));
        }
        D2D1_COLOR_F fg = lerp_color(theme::kMuted, is_close ? theme::kRed : theme::kText, ht);
        float cx = (rc.left + rc.right) * 0.5f;
        float cy = (rc.top + rc.bottom) * 0.5f;
        brush_->SetColor(fg);
        if (kind == 7) {
            rt_->DrawLine({cx - 5.0f, cy}, {cx + 5.0f, cy}, brush_.ptr, 1.3f);
        } else if (kind == 73) {
            rt_->DrawRectangle({cx - 4.5f, cy - 4.5f, cx + 4.5f, cy + 4.5f}, brush_.ptr, 1.3f);
        } else {
            rt_->DrawLine({cx - 4.5f, cy - 4.5f}, {cx + 4.5f, cy + 4.5f}, brush_.ptr, 1.3f);
            rt_->DrawLine({cx + 4.5f, cy - 4.5f}, {cx - 4.5f, cy + 4.5f}, brush_.ptr, 1.3f);
        }
        hits_.push_back({rc, kind, 0});
    };
    draw_win_ctrl({right_x - 30.0f, 14.0f, right_x, 44.0f}, 8, true);
    right_x -= 34.0f;
    draw_win_ctrl({right_x - 30.0f, 14.0f, right_x, 44.0f}, 73, false);
    right_x -= 34.0f;
    draw_win_ctrl({right_x - 30.0f, 14.0f, right_x, 44.0f}, 7, false);
    right_x -= 44.0f;

    // Segmented Pill Toggle: [ • Simple | Advanced ]
    const float tog_w = 160.0f;
    D2D1_RECT_F tog_outer{right_x - tog_w, 14.0f, right_x, 44.0f};
    fill_rrect(tog_outer, 15.0f, theme::kBg);
    draw_rrect(tog_outer, 15.0f, theme::kBorder);
    const float tog_mid = (tog_outer.left + tog_outer.right) * 0.5f;
    D2D1_RECT_F simp_rc{tog_outer.left + 3.0f, tog_outer.top + 3.0f, tog_mid - 1.0f, tog_outer.bottom - 3.0f};
    D2D1_RECT_F adv_rc{tog_mid + 1.0f, tog_outer.top + 3.0f, tog_outer.right - 3.0f, tog_outer.bottom - 3.0f};

    bool simp_hot = !modal_open && pt_in_rect(mouse_dip_, simp_rc);
    bool adv_hot  = !modal_open && pt_in_rect(mouse_dip_, adv_rc);
    float mt = std::clamp(mode_pill_spring_.value, -0.08f, 1.08f);
    float mt_c = std::clamp(mt, 0.0f, 1.0f);
    float thumb_w = simp_rc.right - simp_rc.left;
    float thumb_l = logic::lerp_float(simp_rc.left, adv_rc.left, mt);
    D2D1_RECT_F thumb_rc{thumb_l, simp_rc.top, thumb_l + thumb_w, simp_rc.bottom};
    fill_rrect(thumb_rc, 12.0f, lerp_color(theme::kCardHover, theme::kAmberBg, mt_c));
    draw_rrect(thumb_rc, 12.0f, lerp_color(theme::kBorderStrong, theme::kAmber, mt_c));

    D2D1_COLOR_F dot_col = lerp_color(theme::kGreen, theme::kAmber, mt_c);
    float dot_x = logic::lerp_float(simp_rc.left + 14.0f, adv_rc.left + 10.0f, mt);
    brush_->SetColor(dot_col);
    rt_->FillEllipse(D2D1::Ellipse({dot_x, (simp_rc.top + simp_rc.bottom) * 0.5f}, 3.1f, 3.1f), brush_.ptr);

    D2D1_COLOR_F simp_fg = lerp_color(theme::kText, simp_hot ? theme::kText : theme::kMuted, mt_c);
    D2D1_COLOR_F adv_fg  = lerp_color(adv_hot ? theme::kText : theme::kMuted, theme::kAmber, mt_c);
    draw_text(L"Simple", font_badge_.ptr, {simp_rc.left + 12.0f, simp_rc.top, simp_rc.right, simp_rc.bottom}, simp_fg);
    draw_text(L"Advanced", font_badge_.ptr, {adv_rc.left + 8.0f, adv_rc.top, adv_rc.right, adv_rc.bottom}, adv_fg);
    hits_.push_back({simp_rc, 66, 0});
    hits_.push_back({adv_rc, 66, 1});
    right_x -= (tog_w + 10.0f);

    draw_btn({right_x - 72.0f, 15.0f, right_x, 43.0f}, L"Ctrl+K", theme::kBg, theme::kMuted, 85, 0);
    right_x -= 82.0f;

    if (uinfo.available) {
        std::wstring upd_label = L"Update " + uinfo.latest_version;
        draw_btn({right_x - 106.0f, 15.0f, right_x, 43.0f}, upd_label, theme::kGreenBg, theme::kGreen, 10, 0);
        right_x -= 114.0f;
    }

    const size_t top_drift = engine_.drifted_count();
    if (top_drift > 0) {
        draw_btn({right_x - 76.0f, 15.0f, right_x, 43.0f},
                 L"Drift: " + std::to_wstring(top_drift),
                 theme::kAmberBg, theme::kAmber, 48, 0);
        right_x -= 84.0f;
    }

    // Compact Global Search Box (Ctrl+F) shown in Advanced Mode or when searching
    const bool show_top_search = (advanced_mode_ || search_focused_ || !search_query_.empty() || filter_mode_ != 0);
    if (show_top_search) {
        float search_l = std::max(kRailW + 46.0f, right_x - 250.0f);
        if (right_x - search_l >= 120.0f) {
            D2D1_RECT_F sbox{search_l, 15.0f, right_x, 43.0f};
            fill_rrect(sbox, 8.0f, theme::kBg);
            draw_rrect(sbox, 8.0f, (search_focused_ || !search_query_.empty()) ? theme::kBorderStrong : theme::kBorder);
            std::wstring stxt = search_query_.empty()
                ? (search_focused_ ? L"|" : L"Search tweaks (Ctrl+F)...")
                : (search_query_ + (search_focused_ ? L"|" : L""));
            draw_text(stxt, font_small_mid_.ptr, {sbox.left + 10.0f, sbox.top, sbox.right - 24.0f, sbox.bottom},
                      search_query_.empty() ? theme::kMuted : theme::kText);
            hits_.push_back({sbox, 23, 0});
            if (!search_query_.empty()) {
                draw_btn({sbox.right - 22.0f, sbox.top + 4.0f, sbox.right - 4.0f, sbox.bottom - 4.0f}, L"x", theme::kCard, theme::kMuted, 24, 0);
            }
        }
    }

    int procs = engine_.live_process_count();

    // Gather live counts; defer System Tools snapshots unless viewing System Tools
    auto items = engine_.snapshot_views();
    const size_t repair_cnt = engine_.troubleshooter_count();

    int cat_total[8]{};
    int cat_applied[8]{};
    int cat_rec_total[8]{};
    int cat_rec_applied[8]{};
    int total_all = 0, applied_all = 0, perf_tot = 0, perf_app = 0, deb_tot = 0, deb_app = 0;
    int reboot_cnt = 0;
    int bal_total = 0, bal_done = 0;
    int gb_total = 0, gb_done = 0;
    int lag_total = 0, lag_done = 0;
    auto sys_now = engine_.system_summary();
    for (const auto& tv : items) {
        int c = static_cast<int>(tv.category);
        bool done = (tv.state == TweakState::Applied || tv.state == TweakState::RebootNeeded);
        ++total_all;
        if (done) ++applied_all;
        if (tv.state == TweakState::RebootNeeded) ++reboot_cnt;
        const bool hw_skip = logic::should_skip_tweak_for_hardware(
            tv.id, sys_now.on_battery, sys_now.low_ram, sys_now.has_ssd);
        if (!tv.is_optional && !hw_skip &&
            !logic::should_skip_tweak_for_balanced_preset(tv.id)) {
            ++bal_total;
            if (done) ++bal_done;
        }
        if (logic::is_safe_game_boost_tweak(tv.id) && !hw_skip) {
            ++gb_total;
            if (done) ++gb_done;
        }
        if (logic::is_safe_lag_reduction_tweak(tv.id)) {
            ++lag_total;
            if (done) ++lag_done;
        }
        if (c >= 0 && c < 8) {
            cat_total[c]++;
            if (done) cat_applied[c]++;
            if (!tv.is_optional && !hw_skip) {
                cat_rec_total[c]++;
                if (done) cat_rec_applied[c]++;
            }
            if (c <= 3) { perf_tot++; if (done) perf_app++; }
            else        { deb_tot++;  if (done) deb_app++; }
        }
    }

    // Minimalist Left Navigation Rail (4 items in Simple Mode, 6 items in Advanced Mode)
    float nav_y = kTitleH + 18.0f;
    const bool in_search_mode = (!search_query_.empty() || filter_mode_ != 0);
    const int nav_len = advanced_mode_ ? kAdvNavCount : kSimpleNavCount;
    // Draw spring-gliding active sidebar pill behind nav labels
    if (!in_search_mode) {
        float pill_y = (nav_indicator_y_ >= 0.0f)
                           ? nav_indicator_y_
                           : (kTitleH + 18.0f + static_cast<float>(nav_display_pos(selected_nav_, advanced_mode_)) * 44.0f);
        D2D1_RECT_F active_nr{12.0f, pill_y, kRailW - 12.0f, pill_y + 38.0f};
        fill_rrect(active_nr, 8.0f, theme::kElevated);
        draw_rrect(active_nr, 8.0f, theme::kHairline);
        fill_rrect({active_nr.left + 2.0f, active_nr.top + 9.0f, active_nr.left + 5.0f, active_nr.bottom - 9.0f}, 1.5f, theme::kGreen);
    }

    for (int slot = 0; slot < nav_len; ++slot) {
        const int i = advanced_mode_ ? kAdvNavOrder[slot] : kSimpleNavOrder[slot];
        D2D1_RECT_F nr{12.0f, nav_y, kRailW - 12.0f, nav_y + 38.0f};
        bool sel = (!in_search_mode && selected_nav_ == i);
        bool hot = !modal_open && pt_in_rect(mouse_dip_, nr);
        uint64_t nkey = make_hit_key(1, i);
        if (hot) hovered_hit_key_ = nkey;
        float nht = 0.0f;
        if (auto it = hover_alphas_.find(nkey); it != hover_alphas_.end()) nht = it->second;
        else if (hot) nht = 0.25f;

        if (!sel && nht > 0.01f) {
            fill_rrect(nr, 8.0f, lerp_color(theme::kRail, theme::kCard, nht));
        }
        D2D1_COLOR_F ntxt = sel ? theme::kText : lerp_color(theme::kMuted, theme::kText, nht * 0.75f);
        int icon_id = 0;
        if (i == kNavHome) icon_id = 0;
        else if (i == kNavTools) icon_id = 1;
        else if (i == kNavProfiles) icon_id = 2;
        else if (i == kNavSettings) icon_id = 3;
        else if (i == kNavPerf) icon_id = 4;
        else if (i == kNavDebloat) icon_id = 5;

        draw_nav_icon(icon_id, {nr.left + 18.0f, (nr.top + nr.bottom) * 0.5f}, sel ? theme::kText : ntxt);
        draw_text(nav_display_label(i, advanced_mode_), font_body_mid_.ptr,
                  {nr.left + 36.0f, nr.top, nr.right - (advanced_mode_ ? 46.0f : 22.0f), nr.bottom}, ntxt);

        if (!advanced_mode_) {
            if (sel) {
                brush_->SetColor(theme::kGreen);
                rt_->FillEllipse(D2D1::Ellipse({nr.right - 14.0f, (nr.top + nr.bottom) * 0.5f}, 3.5f, 3.5f), brush_.ptr);
            }
        } else {
            std::wstring cnt;
            bool all_done = false;
            if (i == kNavPerf) {
                cnt = std::to_wstring(perf_app) + L"/" + std::to_wstring(perf_tot);
                all_done = (perf_tot > 0 && perf_app == perf_tot);
            } else if (i == kNavDebloat) {
                cnt = std::to_wstring(deb_app) + L"/" + std::to_wstring(deb_tot);
                all_done = (deb_tot > 0 && deb_app == deb_tot);
            } else if (i == kNavTools) {
                cnt = std::to_wstring(repair_cnt);
            } else if (i == kNavHome && sel) {
                brush_->SetColor(theme::kGreen);
                rt_->FillEllipse(D2D1::Ellipse({nr.right - 14.0f, (nr.top + nr.bottom) * 0.5f}, 3.2f, 3.2f), brush_.ptr);
            }
            if (!cnt.empty()) {
                draw_text(cnt, font_badge_.ptr, {nr.right - 46.0f, nr.top + 8.0f, nr.right - 8.0f, nr.bottom - 8.0f},
                          all_done ? theme::kGreen : theme::kMuted);
            }
        }
        hits_.push_back({nr, 1, i});
        nav_y += 44.0f;
    }

    // Bottom of Sidebar: Clean Safe Mode Active status badge
    const float sb_foot_y = sz.height - kFooterH - 42.0f;
    if (sb_foot_y > nav_y + 12.0f) {
        brush_->SetColor(theme::kBorder);
        rt_->DrawLine({14.0f, sb_foot_y}, {kRailW - 14.0f, sb_foot_y}, brush_.ptr, 1.0f);
        if (!advanced_mode_) {
            draw_animated_checkmark({26.0f, sb_foot_y + 21.0f}, 10.0f, 1.0f, theme::kGreen, 1.8f);
            draw_text(L"Safe Mode Active", font_small_mid_.ptr, {38.0f, sb_foot_y, kRailW - 12.0f, sb_foot_y + 42.0f}, theme::kMuted);
        } else {
            brush_->SetColor(theme::kAmber);
            rt_->FillEllipse(D2D1::Ellipse({26.0f, sb_foot_y + 21.0f}, 3.5f, 3.5f), brush_.ptr);
            draw_text(L"Advanced (" + std::to_wstring(procs) + L" procs)", font_small_mid_.ptr,
                      {38.0f, sb_foot_y, kRailW - 12.0f, sb_foot_y + 42.0f}, theme::kMuted);
        }
    }

    // Main content viewport
    D2D1_RECT_F view_rc{kRailW + 1, kTitleH + 1, sz.width - 1, sz.height - bottom_bar_h - 1};
    rt_->PushAxisAlignedClip(view_rc, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    const float view_slide_y = logic::snap_px(logic::compute_view_transition_offset(view_transition_t_, 10.0f), static_cast<float>(dpi_));
    float content_y = 14.0f + view_slide_y;
    const float card_l = kRailW + 18.0f;
    const float card_r = sz.width - 22.0f;
    const float card_h = 112.0f;
    const double now_ms = qpc_now_ms();
    const float snapped_scroll_y = logic::snap_px(scroll_y_, static_cast<float>(dpi_));
    const int cur_active_idx = active_tweak_idx_.load();
    const int cur_active_repair = active_repair_idx_.load();

    int visible_card_slot = 0;
    auto draw_tweak_card = [&](const TweakView& tv) {
        const int tidx = static_cast<int>(tv.index);
        visible_tweak_indices_.push_back(tidx);
        float exp_raw = 0.0f;
        if (auto eit = card_expand_alphas_.find(tidx); eit != card_expand_alphas_.end()) exp_raw = eit->second;
        const float exp_t = logic::ease_out_quint(std::clamp(exp_raw, 0.0f, 1.0f));
        const float drawer_h = 88.0f * exp_t;
        const float total_card_h = card_h + drawer_h;
        float stag_y = (view_transition_t_ < 1.0f)
                           ? logic::compute_staggered_entrance(view_transition_t_, visible_card_slot++, 12.0f)
                           : 0.0f;
        float y = kTitleH + content_y - snapped_scroll_y + stag_y;
        D2D1_RECT_F cr{card_l, y, card_r, y + total_card_h};
        if (cr.bottom >= kTitleH && cr.top <= sz.height - bottom_bar_h) {
            const wchar_t* st_lbl = L"Default";
            D2D1_COLOR_F st_col = theme::kMuted;
            D2D1_COLOR_F st_bg = theme::kBg;
            D2D1_COLOR_F rail_col = theme::kBorder;
            switch (tv.state) {
                case TweakState::Applied:      st_lbl = L"Applied";       st_col = theme::kGreen; st_bg = theme::kGreenBg; rail_col = theme::kGreen; break;
                case TweakState::Partial:      st_lbl = L"Partial";       st_col = theme::kAmber; st_bg = theme::kAmberBg; rail_col = theme::kAmber; break;
                case TweakState::RebootNeeded: st_lbl = L"Reboot Needed"; st_col = theme::kAmber; st_bg = theme::kAmberBg; rail_col = theme::kAmber; break;
                case TweakState::Error:        st_lbl = L"Error";         st_col = theme::kRed;   st_bg = theme::kRedBg;   rail_col = theme::kRed;   break;
                default: break;
            }

            const bool is_running = (cur_active_idx == static_cast<int>(tv.index));
            const auto sweep = (flash_tweak_idx_ == static_cast<int>(tv.index))
                                   ? logic::compute_completion_sweep(now_ms - flash_start_ms_, 1100.0)
                                   : logic::CompletionSweep{};
            const bool is_flashing = sweep.active;

            bool card_hot = !modal_open && pt_in_rect(mouse_dip_, cr);
            if (card_hot) hovered_card_idx_ = static_cast<int>(tv.index);
            float card_ht = 0.0f;
            if (auto it = card_hover_alphas_.find(static_cast<int>(tv.index)); it != card_hover_alphas_.end()) {
                card_ht = it->second;
            }
            bool card_kbd_focus = (!modal_open && focused_tweak_idx_ == static_cast<int>(tv.index));
            float hi = card_kbd_focus ? 1.0f : card_ht;
            D2D1_COLOR_F card_bg = lerp_color(theme::kCard, theme::kCardHover, hi * 0.72f);
            D2D1_COLOR_F card_border = card_kbd_focus ? theme::kText : lerp_color(theme::kBorder, theme::kBorderStrong, card_ht);

            D2D1_COLOR_F glow_col = (tv.state == TweakState::Error) ? theme::kRed
                                  : (tv.state == TweakState::RebootNeeded ? theme::kAmber : theme::kGreen);
            if (is_running) {
                float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(std::fmod(now_ms, 850.0)) * 0.00739f);
                card_bg = theme::kCardHover;
                card_border = D2D1::ColorF(theme::kGreen.r, theme::kGreen.g, theme::kGreen.b, 0.45f + 0.55f * pulse);
                rail_col = theme::kGreen;
            } else if (is_flashing) {
                card_bg = lerp_color(theme::kCard, theme::kCardHover, 0.35f + 0.65f * sweep.border_alpha);
                card_border = lerp_color(theme::kBorder, glow_col, 0.25f + 0.75f * sweep.border_alpha);
            }

            fill_rrect(cr, 10.0f, card_bg);
            // Subtle top inner highlight inset cleanly inside rounded corners
            brush_->SetColor(theme::kTopHighlight);
            rt_->DrawLine({cr.left + 10.0f, cr.top + 1.5f}, {cr.right - 10.0f, cr.top + 1.5f}, brush_.ptr, 1.0f);

            // Rounded inset left status accent pill (aligned inside card corners)
            float rail_w = logic::lerp_float(3.0f, 4.0f, hi);
            fill_rrect({cr.left + 2.0f, cr.top + 12.0f, cr.left + 2.0f + rail_w, cr.bottom - 12.0f}, rail_w * 0.5f, rail_col);

            // Active running scanner inset cleanly inside rounded card
            if (is_running) {
                float cw = cr.right - cr.left - 16.0f;
                float scan_w = cw * 0.28f;
                float phase = static_cast<float>(std::fmod(now_ms, 950.0)) / 950.0f;
                float sl = (cr.left + 8.0f) + (cw + scan_w) * phase - scan_w;
                float cl = std::max(cr.left + 8.0f, sl);
                float crx = std::min(cr.right - 8.0f, sl + scan_w);
                if (crx > cl) {
                    fill_rrect({cl, cr.top + 2.0f, crx, cr.bottom - 2.0f}, 6.0f,
                               D2D1::ColorF(theme::kGreen.r, theme::kGreen.g, theme::kGreen.b, 0.12f));
                    fill_rrect({cl, cr.top + 1.0f, crx, cr.top + 3.0f}, 1.0f, theme::kGreen);
                }
            } else if (is_flashing && sweep.sweep_alpha > 0.01f) {
                float cw = cr.right - cr.left - 16.0f;
                float beam_w = cw * 0.30f;
                float bl = (cr.left + 8.0f) + (cw + beam_w) * sweep.sweep_pos - beam_w;
                float cl = std::max(cr.left + 8.0f, bl);
                float crx = std::min(cr.right - 8.0f, bl + beam_w);
                if (crx > cl) {
                    fill_rrect({cl, cr.top + 2.0f, crx, cr.bottom - 2.0f}, 6.0f,
                               D2D1::ColorF(glow_col.r, glow_col.g, glow_col.b, sweep.sweep_alpha * 0.36f));
                    fill_rrect({cl, cr.top + 1.0f, crx, cr.top + 3.0f}, 1.0f,
                               D2D1::ColorF(glow_col.r, glow_col.g, glow_col.b, sweep.sweep_alpha * 1.2f));
                }
            }

            brush_->SetColor(card_border);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect({cr.left + 0.5f, cr.top + 0.5f, cr.right - 0.5f, cr.bottom - 0.5f}, 10.0f, 10.0f),
                                      brush_.ptr, (is_running || is_flashing) ? 1.5f : 1.0f);
            if (!modal_open && card_ht > 0.02f) {
                draw_spotlight_border(cr, 10.0f, card_ht * 0.9f);
            }

            // Clickable left card body expands/collapses inline details drawer
            {
                const float body_r = (tv.id == L"bloatware_av_remove") ? (cr.right - 224.0f) : (cr.right - 122.0f);
                auto clipped_body = logic::clip_rect_vertical({cr.left, cr.top, body_r, cr.top + card_h},
                                                              kTitleH + 1.0f, sz.height - bottom_bar_h - 1.0f);
                if (clipped_body) {
                    hits_.push_back({{clipped_body->left, clipped_body->top, clipped_body->right, clipped_body->bottom}, 82, tidx});
                }
            }

            const float text_r = (tv.id == L"bloatware_av_remove") ? (cr.right - 228.0f) : (cr.right - 124.0f);
            draw_text(tv.name, font_title_.ptr, {cr.left + 18.0f, cr.top + 10.0f, text_r, cr.top + 34.0f}, theme::kText);
            draw_text(tv.description, font_small_.ptr, {cr.left + 18.0f, cr.top + 36.0f, text_r, cr.top + 74.0f}, theme::kMuted);

            // Bottom-left status badge row + animated checkmark + concise live detail
            float px = cr.left + 18.0f;
            const float py = cr.top + card_h - 30.0f;
            const float ph = 22.0f;
            const bool show_chk = (!is_running && tv.state == TweakState::Applied);
            float st_w = (tv.state == TweakState::RebootNeeded) ? 104.0f
                       : (is_running ? 88.0f : (show_chk ? 80.0f : 68.0f));
            D2D1_RECT_F badge{px, py, px + st_w, py + ph};
            fill_rrect(badge, 6.0f, is_running ? theme::kGreenBg : st_bg);
            draw_rrect(badge, 6.0f, is_running ? theme::kGreen : (tv.state == TweakState::Default ? theme::kBorder : st_col));
            if (show_chk) {
                float chk_t = is_flashing ? std::clamp(static_cast<float>((now_ms - flash_start_ms_) / 360.0), 0.0f, 1.0f) : 1.0f;
                draw_animated_checkmark({badge.left + 11.0f, (badge.top + badge.bottom) * 0.5f}, 9.5f, chk_t, theme::kGreen, 1.8f);
                draw_text(st_lbl, font_badge_.ptr, {badge.left + 14.0f, badge.top, badge.right - 2.0f, badge.bottom}, st_col);
            } else {
                draw_text(is_running ? L"Working..." : st_lbl, font_badge_.ptr, badge, is_running ? theme::kGreen : st_col);
            }
            px += st_w + 8.0f;

            if (!advanced_mode_) {
                std::wstring_view imp = logic::tweak_impact_tag(static_cast<int>(tv.category), tv.id);
                float imp_w = (imp.size() > 10) ? 94.0f : 78.0f;
                D2D1_RECT_F imp_rc{px, py, px + imp_w, py + ph};
                fill_rrect(imp_rc, 6.0f, theme::kBg);
                draw_rrect(imp_rc, 6.0f, theme::kBorderStrong);
                draw_text(std::wstring(imp), font_badge_.ptr, imp_rc, theme::kSubtleText);
                px += imp_w + 8.0f;
            }
            if (tv.is_optional) {
                D2D1_RECT_F opt_rc{px, py, px + 114.0f, py + ph};
                fill_rrect(opt_rc, 6.0f, theme::kAmberBg);
                draw_rrect(opt_rc, 6.0f, theme::kAmber);
                draw_text(L"Caution: Optional", font_badge_.ptr, opt_rc, theme::kAmber);
                px += 122.0f;
            }
            if (!logic::anti_cheat_conflict_warning(tv.id, sys_now.anti_cheat.has_vanguard,
                                                    sys_now.anti_cheat.has_faceit,
                                                    sys_now.anti_cheat.has_eac).empty()) {
                D2D1_RECT_F ac_rc{px, py, px + 84.0f, py + ph};
                fill_rrect(ac_rc, 6.0f, theme::kRedBg);
                draw_rrect(ac_rc, 6.0f, theme::kRed);
                draw_text(L"AC Warning", font_badge_.ptr, ac_rc, theme::kRed);
                px += 92.0f;
            }

            if (text_r - px > 60.0f) {
                draw_text(is_running ? L"Applying changes..." : tv.detail, font_small_mid_.ptr,
                          {px + 2.0f, py, text_r, py + ph}, is_running ? theme::kText : theme::kMuted);
            }

            // Clean right-aligned spring toggle switch + [?] info button (+ inline Edit AV List button on bloatware_av_remove)
            const float btn_y1 = cr.top + (card_h - 32.0f) * 0.5f;
            const float btn_y2 = btn_y1 + 32.0f;
            if (tv.id == L"bloatware_av_remove") {
                draw_btn({cr.right - 216.0f, btn_y1, cr.right - 118.0f, btn_y2}, L"Edit AV List",
                         theme::kBg, theme::kText, 92, 0, true);
            }
            const bool card_on = (tv.state == TweakState::Applied || tv.state == TweakState::RebootNeeded);
            const int tog_kind = card_on ? 3 : 2;
            D2D1_RECT_F tog_rc{cr.right - 108.0f, cr.top + (card_h - 26.0f) * 0.5f, cr.right - 56.0f, cr.top + (card_h + 26.0f) * 0.5f};
            auto clipped_tog = logic::clip_rect_vertical({tog_rc.left, tog_rc.top, tog_rc.right, tog_rc.bottom},
                                                         kTitleH + 1.0f, sz.height - bottom_bar_h - 1.0f);
            if (clipped_tog) {
                D2D1_RECT_F thit{clipped_tog->left, clipped_tog->top, clipped_tog->right, clipped_tog->bottom};
                bool thot = !modal_open && pt_in_rect(mouse_dip_, thit);
                uint64_t tkey = make_hit_key(tog_kind, tidx);
                if (thot) hovered_hit_key_ = tkey;
                bool tpress = (!modal_open && thot && pressed_hit_key_ == tkey);
                float tanim = card_on ? 1.0f : 0.0f;
                if (auto tit = tweak_toggle_anims_.find(tidx); tit != tweak_toggle_anims_.end()) tanim = tit->second;
                draw_toggle_switch(tog_rc, tanim, thot, tpress, is_running);
                hits_.push_back({thit, tog_kind, tidx});
            }
            draw_btn({cr.right - 44.0f, btn_y1, cr.right - 14.0f, btn_y2}, L"?",
                     theme::kBg, theme::kSubtleText, 9, tidx, true);

            // Inline Expandable Details Drawer (click card body to reveal What it does + Safety note)
            if (drawer_h > 4.0f) {
                const float div_y = cr.top + card_h;
                brush_->SetColor(theme::kHairline);
                rt_->DrawLine({cr.left + 16.0f, div_y}, {cr.right - 16.0f, div_y}, brush_.ptr, 1.0f);
                if (exp_t > 0.25f) {
                    const float da = std::clamp((exp_t - 0.25f) / 0.75f, 0.0f, 1.0f);
                    D2D1_RECT_F dclip{cr.left + 16.0f, div_y + 4.0f, cr.right - 16.0f, cr.bottom - 6.0f};
                    if (dclip.bottom > dclip.top + 4.0f) {
                        rt_->PushAxisAlignedClip(dclip, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                        D2D1_COLOR_F tcol{theme::kSubtleText.r, theme::kSubtleText.g, theme::kSubtleText.b, da};
                        D2D1_COLOR_F scol{theme::kGreen.r, theme::kGreen.g, theme::kGreen.b, da};
                        draw_text(L"What it does: " + tv.what_it_does, font_small_.ptr,
                                  {dclip.left, div_y + 6.0f, dclip.right, div_y + 42.0f}, tcol);
                        draw_text(L"Safety: " + tv.safety_note, font_small_.ptr,
                                  {dclip.left, div_y + 46.0f, dclip.right, cr.bottom - 6.0f},
                                  tv.is_optional ? D2D1::ColorF(theme::kAmber.r, theme::kAmber.g, theme::kAmber.b, da) : scol);
                        if (scroll_y_ > 1.0f && top_fade_brush_) {
        top_fade_brush_->SetStartPoint({0.0f, kTitleH + 1.0f});
        top_fade_brush_->SetEndPoint({0.0f, kTitleH + 25.0f});
        rt_->FillRectangle({kRailW + 1.0f, kTitleH + 1.0f, sz.width - 12.0f, kTitleH + 25.0f}, top_fade_brush_.ptr);
    }
    if (max_scroll_ - scroll_y_ > 1.0f && bot_fade_brush_) {
        const float bot_y = sz.height - bottom_bar_h - 1.0f;
        bot_fade_brush_->SetStartPoint({0.0f, bot_y - 24.0f});
        bot_fade_brush_->SetEndPoint({0.0f, bot_y});
        rt_->FillRectangle({kRailW + 1.0f, bot_y - 24.0f, sz.width - 12.0f, bot_y}, bot_fade_brush_.ptr);
    }

    rt_->PopAxisAlignedClip();
                    }
                }
            }
        }
        content_y += total_card_h + 10.0f;
    };

    // ==================== GLOBAL SEARCH / AUDIT FILTER RESULTS ====================
    if (in_search_mode) {
        float fy = kTitleH + content_y - snapped_scroll_y;
        if (fy + 38.0f >= kTitleH && fy <= sz.height - bottom_bar_h) {
            float px = card_l;
            for (int f = 0; f < 5; ++f) {
                std::wstring lbl = kFilterLabels[f];
                if (f == 1 && applied_all > 0) lbl += L" (" + std::to_wstring(applied_all) + L")";
                else if (f == 3 && reboot_cnt > 0) lbl += L" (" + std::to_wstring(reboot_cnt) + L")";
                float pw = (f == 1 || f == 3) ? 98.0f : 76.0f;
                bool active = (filter_mode_ == f);
                draw_btn({px, fy, px + pw, fy + 32.0f}, lbl,
                         active ? theme::kCardHover : theme::kCard,
                         active ? theme::kText : theme::kMuted, 22, f, true);
                px += pw + 6.0f;
            }
            draw_btn({card_r - 134, fy, card_r, fy + 32.0f}, L"Clear Search (Esc)", theme::kCard, theme::kMuted, 24, 0, true);
        }
        content_y += 44.0f;

        int last_cat = -1;
        size_t shown = 0;
        for (const auto& tv : items) {
            if (!logic::matches_tweak_filter(tv.name, tv.description, search_query_, filter_mode_,
                                             static_cast<int>(tv.state), tv.is_optional)) {
                continue;
            }
            if (static_cast<int>(tv.category) != last_cat) {
                last_cat = static_cast<int>(tv.category);
                if (shown > 0) content_y += 6.0f;
                float hy = kTitleH + content_y - snapped_scroll_y;
                if (hy + 26.0f >= kTitleH && hy <= sz.height - bottom_bar_h) {
                    draw_text(category_label(tv.category), font_title_.ptr, {card_l + 2, hy, card_r, hy + 24.0f}, theme::kText);
                }
                content_y += 28.0f;
            }
            draw_tweak_card(tv);
            ++shown;
        }
        if (shown == 0) {
            float ey = kTitleH + content_y - snapped_scroll_y;
            draw_text(L"No tweaks match the current search or filter.", font_body_.ptr, {card_l + 4, ey, card_r, ey + 30.0f}, theme::kMuted);
            content_y += 40.0f;
        }
    }
    // ==================== 4. HOME (Minimalist 1-Click Beginner Dashboard) ====================
    else if (selected_nav_ == kNavHome) {
        const float avail_w = (card_r - card_l);
        const float hero_w = std::clamp(avail_w - 40.0f, 560.0f, 740.0f);
        const float hero_l = kRailW + ((sz.width - kRailW) - hero_w) * 0.5f;
        const float hero_r = hero_l + hero_w;
        const float avail_h = sz.height - kTitleH - bottom_bar_h;
        auto home_comp = engine_.last_opt_comparison();
        const float total_home_h = 430.0f + (sys_now.monitor.needs_fix() ? 54.0f : 0.0f) + (home_comp.valid ? 66.0f : 0.0f);
        const float top_pad = std::max(18.0f, (avail_h - total_home_h) * 0.40f);
        content_y = top_pad + view_slide_y;

        // Centered Hero Heading & Subtitle
        float hy = kTitleH + content_y - snapped_scroll_y;
        draw_text(L"Optimize your PC for gaming", font_hero_.ptr, {hero_l, hy, hero_r, hy + 38.0f}, theme::kText);
        draw_text(L"One click to lower latency, reduce ping, and boost game smoothness safely.",
                  font_subtitle_.ptr, {hero_l, hy + 42.0f, hero_r, hy + 66.0f}, theme::kMuted);
        content_y += 88.0f;

        // Centered Hero Card with Large Emerald 1-Click CTA + Trust Pill
        float hcy = kTitleH + content_y - snapped_scroll_y;
        D2D1_RECT_F hero_card{hero_l, hcy, hero_r, hcy + 178.0f};
        if (hero_card.bottom >= kTitleH && hero_card.top <= sz.height - bottom_bar_h) {
            fill_rrect(hero_card, 12.0f, theme::kCard);
            draw_rrect(hero_card, 12.0f, theme::kBorder);
            if (!modal_open && pt_in_rect(mouse_dip_, hero_card)) {
                draw_spotlight_border(hero_card, 12.0f, 0.75f);
            }

            // Large Solid Emerald 1-Click Optimization Button
            const float cta_w = std::min(344.0f, hero_w - 48.0f);
            const float cta_l = hero_l + (hero_w - cta_w) * 0.5f;
            D2D1_RECT_F cta_rc{cta_l, hero_card.top + 30.0f, cta_l + cta_w, hero_card.top + 96.0f};
            bool cta_hot = !modal_open && pt_in_rect(mouse_dip_, cta_rc);
            uint64_t cta_key = make_hit_key(67, 0);
            if (cta_hot) hovered_hit_key_ = cta_key;
            bool cta_pressed = (!modal_open && cta_hot && pressed_hit_key_ == cta_key);
            float cta_ht = 0.0f;
            if (auto it = hover_alphas_.find(cta_key); it != hover_alphas_.end()) cta_ht = it->second;
            else if (cta_hot) cta_ht = 0.25f;

            float cta_lift = cta_pressed ? 1.5f : (-2.0f * cta_ht);
            D2D1_RECT_F cta_dr{cta_rc.left, cta_rc.top + cta_lift, cta_rc.right, cta_rc.bottom + cta_lift};
            D2D1_COLOR_F outer_glow = theme::kGreen;
            outer_glow.a = 0.07f + cta_ht * 0.10f;
            fill_rrect({cta_dr.left - 6.0f, cta_dr.top - 4.0f, cta_dr.right + 6.0f, cta_dr.bottom + 7.0f}, 14.0f, outer_glow);
            D2D1_COLOR_F glow_bg = theme::kGreen;
            glow_bg.a = 0.14f + cta_ht * 0.14f;
            fill_rrect({cta_dr.left - 2.5f, cta_dr.top - 2.0f, cta_dr.right + 2.5f, cta_dr.bottom + 3.5f}, 12.0f, glow_bg);

            const float bp = batch_progress_.load();
            if (bp >= 0.0f) {
                // Morph CTA into a live in-button fill bar showing exact module progress
                float bp_c = std::clamp(bp, 0.02f, 1.0f);
                fill_rrect(cta_dr, 10.0f, theme::kGreenBg);
                draw_rrect(cta_dr, 10.0f, theme::kGreen);
                float fw = std::max(14.0f, (cta_dr.right - cta_dr.left) * bp_c);
                fill_rrect({cta_dr.left, cta_dr.top, cta_dr.left + fw, cta_dr.bottom}, 10.0f, theme::kGreenSolid);
                std::wstring step_lbl;
                {
                    std::lock_guard lock(ui_mtx_);
                    step_lbl = batch_step_label_;
                }
                std::wstring pct_title = L"Optimizing PC... " + std::to_wstring(static_cast<int>(bp_c * 100.0f)) + L"%";
                draw_text(pct_title, font_cta_.ptr, {cta_dr.left + 10.0f, cta_dr.top + 10.0f, cta_dr.right - 10.0f, cta_dr.top + 38.0f}, theme::hex(0xFFFFFF));
                draw_text(step_lbl.empty() ? L"Applying safe tweaks..." : step_lbl, font_cta_sub_.ptr,
                          {cta_dr.left + 10.0f, cta_dr.top + 36.0f, cta_dr.right - 10.0f, cta_dr.bottom - 8.0f}, theme::hex(0xE6FFF5, 0.95f));
            } else {
                D2D1_COLOR_F cta_fill = cta_pressed
                    ? lerp_color(theme::kGreenSolid, theme::kBg, 0.22f)
                    : lerp_color(theme::kGreenSolid, theme::kGreenSolidHover, cta_ht);
                fill_rrect(cta_dr, 10.0f, cta_fill);
                brush_->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.16f + cta_ht * 0.10f));
                rt_->DrawLine({cta_dr.left + 12.0f, cta_dr.top + 1.5f}, {cta_dr.right - 12.0f, cta_dr.top + 1.5f}, brush_.ptr, 1.0f);

                if (now_ms >= batch_flash_start_ms_ && (now_ms - batch_flash_start_ms_) < 1100.0) {
                    auto sw = logic::compute_completion_sweep(now_ms - batch_flash_start_ms_, 1100.0);
                    if (sw.active && sw.sweep_alpha > 0.01f) {
                        float bw = cta_w * 0.30f;
                        float bl = cta_dr.left + (cta_w + bw) * sw.sweep_pos - bw;
                        float cl = std::max(cta_dr.left, bl);
                        float crx = std::min(cta_dr.right, bl + bw);
                        if (crx > cl) {
                            fill_rrect({cl, cta_dr.top, crx, cta_dr.bottom}, 8.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, sw.sweep_alpha * 0.65f));
                        }
                    }
                }

                const bool bal_all_on = (bal_total > 0 && bal_done >= bal_total);
                std::wstring cta_title = busy_.load() ? L"Optimizing your PC..."
                                       : (bal_all_on ? L"PC Optimized  (Re-Run)" : L"Start 1-Click Optimization");
                std::wstring cta_sub = L"Applies " + std::to_wstring(bal_total) + L" safe recommended tweaks  \u2022  100% reversible";
                draw_text(cta_title, font_cta_.ptr, {cta_dr.left + 10.0f, cta_dr.top + 10.0f, cta_dr.right - 10.0f, cta_dr.top + 38.0f}, theme::hex(0xFFFFFF));
                draw_text(cta_sub, font_cta_sub_.ptr, {cta_dr.left + 10.0f, cta_dr.top + 36.0f, cta_dr.right - 10.0f, cta_dr.bottom - 8.0f}, theme::hex(0xE6FFF5, 0.92f));
            }
            hits_.push_back({cta_rc, 67, 0});

            // Trust Pill beneath CTA
            const float pill_w = std::min(460.0f, hero_w - 40.0f);
            const float pill_l = hero_l + (hero_w - pill_w) * 0.5f;
            D2D1_RECT_F trust_rc{pill_l, hero_card.top + 118.0f, pill_l + pill_w, hero_card.top + 150.0f};
            fill_rrect(trust_rc, 8.0f, theme::kCardHover);
            draw_rrect(trust_rc, 8.0f, theme::kBorder);
            draw_animated_checkmark({trust_rc.left + 18.0f, (trust_rc.top + trust_rc.bottom) * 0.5f}, 9.5f, 1.0f, theme::kGreen, 1.7f);
            std::wstring trust_txt = std::wstring(L"Anti-Cheat Safe (Vanguard, Faceit, EAC)   \u2022   ") +
                                     (engine_.has_backup_snapshot() ? L"System Restore Point created" : L"Auto Restore Point included");
            draw_text(trust_txt, font_small_mid_.ptr, {trust_rc.left + 30.0f, trust_rc.top, trust_rc.right - 12.0f, trust_rc.bottom}, theme::kMuted);
        }
        content_y += 196.0f;

        // 3 Minimalist Feature Cards Side-by-Side (Game Boost, Lag Reduction, Cache Clean)
        float fcy = kTitleH + content_y - snapped_scroll_y;
        const float gap = 14.0f;
        const float col_w = (hero_w - gap * 2.0f) / 3.0f;
        const float col_h = 144.0f;

        std::wstring clean_last = engine_.last_shader_clean_summary();
        struct QuickCard {
            int icon_id;
            const wchar_t* title;
            std::wstring desc;
            bool active;
            const wchar_t* badge_txt;
            int hit_kind;
        };
        const QuickCard qcards[3] = {
            {6, L"Game Boost", L"Improves mouse/keyboard response and thread scheduling.",
             (gb_total > 0 && gb_done == gb_total), (gb_total > 0 && gb_done == gb_total) ? L"Active" : L"Ready", 74},
            {7, L"Lag Reduction", L"Optimizes TCP & DNS for lower multiplayer ping.",
             (lag_total > 0 && lag_done == lag_total), (lag_total > 0 && lag_done == lag_total) ? L"Active" : L"Ready", 75},
            {8, L"Cache Clean", clean_last.empty() ? L"Cleans temporary shader caches and disk clutter." : clean_last,
             !clean_last.empty(), clean_last.empty() ? L"Ready" : L"Cleaned", 57}
        };

        if (fcy + col_h >= kTitleH && fcy <= sz.height - bottom_bar_h) {
            for (int ci = 0; ci < 3; ++ci) {
                float cl = hero_l + static_cast<float>(ci) * (col_w + gap);
                float q_stag = (view_transition_t_ < 1.0f)
                                   ? logic::compute_staggered_entrance(view_transition_t_, ci + 1, 14.0f)
                                   : 0.0f;
                D2D1_RECT_F qc{cl, fcy + q_stag, cl + col_w, fcy + col_h + q_stag};
                bool hot = !modal_open && pt_in_rect(mouse_dip_, qc);
                uint64_t qk = make_hit_key(qcards[ci].hit_kind, 0);
                if (hot) hovered_hit_key_ = qk;
                bool pressed = (!modal_open && hot && pressed_hit_key_ == qk);
                float qht = 0.0f;
                if (auto it = hover_alphas_.find(qk); it != hover_alphas_.end()) qht = it->second;
                else if (hot) qht = 0.25f;

                float qlift = pressed ? 1.0f : (-2.5f * qht);
                D2D1_RECT_F qdr{qc.left, qc.top + qlift, qc.right, qc.bottom + qlift};
                if (qht > 0.02f && !pressed) {
                    fill_rrect({qdr.left + 1.0f, qdr.top + 5.0f, qdr.right - 1.0f, qdr.bottom + 6.0f},
                               11.0f, D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.26f * qht));
                }
                fill_rrect(qdr, 10.0f, lerp_color(theme::kCard, theme::kCardHover, qht));
                draw_rrect(qdr, 10.0f, lerp_color(theme::kBorder, qcards[ci].active ? theme::kGreen : theme::kBorderStrong, qht));
                if (!modal_open && qht > 0.02f) {
                    draw_spotlight_border(qdr, 10.0f, qht);
                }

                draw_nav_icon(qcards[ci].icon_id, {qdr.left + 24.0f, qdr.top + 28.0f}, theme::kSubtleText);
                draw_text(qcards[ci].title, font_title_.ptr, {qdr.left + 40.0f, qdr.top + 16.0f, qdr.right - 14.0f, qdr.top + 40.0f}, theme::kText);
                draw_text(qcards[ci].desc, font_small_.ptr, {qdr.left + 16.0f, qdr.top + 48.0f, qdr.right - 16.0f, qdr.bottom - 44.0f}, theme::kMuted);

                // Compact Status Pill (• Ready / • Active / • Cleaned)
                D2D1_RECT_F stp{qdr.left + 16.0f, qdr.bottom - 34.0f, qdr.left + 84.0f, qdr.bottom - 14.0f};
                fill_rrect(stp, 10.0f, theme::kGreenBg);
                draw_rrect(stp, 10.0f, D2D1::ColorF(theme::kGreen.r, theme::kGreen.g, theme::kGreen.b, qcards[ci].active ? 0.75f : 0.35f));
                brush_->SetColor(theme::kGreen);
                rt_->FillEllipse(D2D1::Ellipse({stp.left + 11.0f, (stp.top + stp.bottom) * 0.5f}, 2.8f, 2.8f), brush_.ptr);
                draw_text(qcards[ci].badge_txt, font_badge_.ptr, {stp.left + 12.0f, stp.top, stp.right - 2.0f, stp.bottom}, theme::kGreen);

                hits_.push_back({qc, qcards[ci].hit_kind, 0});
            }
        }
        content_y += col_h + 14.0f;

        // Compact Live Game Booster Strip (EcoQoS Background Throttler)
        {
            const size_t eco_cnt = engine_.throttled_hog_count();
            float gy = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F gbar{hero_l, gy, hero_r, gy + 58.0f};
            if (gbar.bottom >= kTitleH && gbar.top <= sz.height - bottom_bar_h) {
                fill_rrect(gbar, 10.0f, theme::kCard);
                draw_rrect(gbar, 10.0f, eco_cnt > 0 ? theme::kGreen : theme::kBorder);
                std::wstring gtitle = (eco_cnt > 0)
                    ? (L"EcoQoS Game Booster Active (" + std::to_wstring(eco_cnt) + L" hog(s) throttled)")
                    : L"Live Game Booster (EcoQoS)";
                std::wstring gsub = (eco_cnt > 0)
                    ? L"Background browsers & updaters throttled; Discord, IDM & anti-cheats spared."
                    : L"Throttle background browsers & updaters before launching PUBG or FPS games.";
                draw_text(gtitle, font_title_.ptr, {gbar.left + 16.0f, gbar.top + 7.0f, gbar.right - 278.0f, gbar.top + 29.0f},
                          eco_cnt > 0 ? theme::kGreen : theme::kText);
                draw_text(gsub, font_small_mid_.ptr, {gbar.left + 16.0f, gbar.top + 30.0f, gbar.right - 278.0f, gbar.bottom - 7.0f},
                          theme::kMuted);
                draw_btn({gbar.right - 270.0f, gbar.top + 13.0f, gbar.right - 134.0f, gbar.bottom - 13.0f},
                         L"Throttle Hogs", theme::kGreenBg, theme::kGreen, 95, 0, true);
                draw_btn({gbar.right - 126.0f, gbar.top + 13.0f, gbar.right - 12.0f, gbar.bottom - 13.0f},
                         L"Restore Prio", theme::kBg, theme::kSubtleText, 96, 0, true);
            }
            content_y += 70.0f;
        }

        if (sys_now.monitor.needs_fix()) {
            float my = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F mrc{hero_l, my, hero_r, my + 44.0f};
            if (mrc.bottom >= kTitleH && mrc.top <= sz.height - bottom_bar_h) {
                fill_rrect(mrc, 10.0f, theme::kAmberBg);
                draw_rrect(mrc, 10.0f, theme::kAmber);
                std::wstring mtxt = L"Monitor running at " + std::to_wstring(sys_now.monitor.current_hz) +
                                    L" Hz (supports up to " + std::to_wstring(sys_now.monitor.max_hz) + L" Hz)";
                draw_text(mtxt, font_small_mid_.ptr, {mrc.left + 14.0f, mrc.top, mrc.right - 160.0f, mrc.bottom}, theme::kAmber);
                draw_btn({mrc.right - 150.0f, mrc.top + 7.0f, mrc.right - 10.0f, mrc.bottom - 7.0f},
                         L"Switch to " + std::to_wstring(sys_now.monitor.max_hz) + L" Hz",
                         theme::kGreenBg, theme::kGreen, 76, 0, true);
            }
            content_y += 54.0f;
        }

        const auto& comp = home_comp;
        if (comp.valid) {
            float by = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F brc{hero_l, by, hero_r, by + 56.0f};
            if (brc.bottom >= kTitleH && brc.top <= sz.height - bottom_bar_h) {
                fill_rrect(brc, 10.0f, theme::kCard);
                draw_rrect(brc, 10.0f, theme::kGreen);
                std::wstring hdr = comp.preset_name + L"  -  Before vs After";
                draw_text(hdr, font_badge_.ptr, {brc.left + 14.0f, brc.top + 6.0f, brc.right - 44.0f, brc.top + 24.0f}, theme::kGreen);
                std::wstring delta = L"Procs: " + std::to_wstring(comp.before_procs) + L" -> " + std::to_wstring(comp.after_procs) +
                                     L"   |   RAM Used: " + std::to_wstring(comp.before_ram_mb) + L" -> " + std::to_wstring(comp.after_ram_mb) + L" MB" +
                                     L"   |   Timer: " + logic::format_timer_ms(comp.before_timer_100ns) + L" -> " + logic::format_timer_ms(comp.after_timer_100ns);
                if (comp.before_ping_ms >= 0 && comp.after_ping_ms >= 0) {
                    delta += L"   |   Ping: " + std::to_wstring(comp.before_ping_ms) + L" -> " + std::to_wstring(comp.after_ping_ms) + L" ms";
                }
                draw_text(delta, font_small_mid_.ptr, {brc.left + 14.0f, brc.top + 26.0f, brc.right - 44.0f, brc.bottom - 4.0f}, theme::kSubtleText);
                draw_btn({brc.right - 34.0f, brc.top + 14.0f, brc.right - 10.0f, brc.top + 40.0f}, L"X", theme::kBg, theme::kMuted, 77, 0, true);
            }
            content_y += 66.0f;
        }
    }
    // ==================== 0. PERFORMANCE & 1. DEBLOAT ====================
    else if (selected_nav_ == kNavPerf || selected_nav_ == kNavDebloat) {
        const bool is_perf = (selected_nav_ == kNavPerf);
        const int sub_count = 4;
        const int active_sub = is_perf ? perf_sub_ : debloat_sub_;
        const int active_cat = logic::map_nav_to_category(selected_nav_, active_sub);

        // Clean underline-style horizontal sub-tabs + Apply/Revert Category buttons
        float ty = kTitleH + content_y - snapped_scroll_y;
        if (ty + 40.0f >= kTitleH && ty <= sz.height - bottom_bar_h) {
            brush_->SetColor(theme::kBorder);
            rt_->DrawLine({card_l, ty + 35.0f}, {card_r, ty + 35.0f}, brush_.ptr, 1.0f);

            float avail_w = (card_r - card_l) - 242.0f;
            float sw = std::clamp((avail_w - (sub_count - 1) * 6.0f) / static_cast<float>(sub_count), 116.0f, 168.0f);
            float tx = card_l;
            for (int s = 0; s < sub_count; ++s) {
                int cidx = is_perf ? s : (4 + s);
                std::wstring slbl = std::wstring(is_perf ? kPerfSubLabels[s] : kDebloatSubLabels[s]) +
                                    L" (" + std::to_wstring(cat_applied[cidx]) + L"/" + std::to_wstring(cat_total[cidx]) + L")";
                bool sel = (active_sub == s);
                D2D1_RECT_F tr{tx, ty, tx + sw, ty + 34.0f};
                auto clipped = logic::clip_rect_vertical({tr.left, tr.top, tr.right, tr.bottom}, kTitleH + 1.0f, sz.height - bottom_bar_h - 1.0f);
                if (clipped) {
                    D2D1_RECT_F hit_r{clipped->left, clipped->top, clipped->right, clipped->bottom};
                    bool hot = !modal_open && pt_in_rect(mouse_dip_, hit_r);
                    draw_text(slbl, font_badge_.ptr, tr, (sel || hot) ? theme::kText : theme::kMuted);
                    if (sel) {
                        target_sub_l_ = tr.left + 8.0f;
                        target_sub_r_ = tr.right - 8.0f;
                        if (sub_underline_l_ < 0.0f) {
                            sub_underline_l_ = target_sub_l_;
                            sub_underline_r_ = target_sub_r_;
                        }
                    }
                    hits_.push_back({hit_r, 39, s});
                }
                tx += sw + 6.0f;
            }
            if (sub_underline_l_ >= 0.0f && sub_underline_r_ > sub_underline_l_) {
                float ul_l = logic::snap_px(sub_underline_l_, static_cast<float>(dpi_));
                float ul_r = logic::snap_px(sub_underline_r_, static_cast<float>(dpi_));
                fill_rrect({ul_l, ty + 32.5f, ul_r, ty + 35.5f}, 1.5f, theme::kGreen);
            }
            bool cat_all_applied = (active_cat >= 0 && active_cat < 8 &&
                                    cat_rec_total[active_cat] > 0 &&
                                    cat_rec_applied[active_cat] == cat_rec_total[active_cat]);
            draw_btn({card_r - 228, ty + 1, card_r - 116, ty + 31}, L"Apply Category",
                     cat_all_applied ? theme::kGreenBg : theme::kBtnPrimary,
                     cat_all_applied ? theme::kGreen : theme::kText, 40, active_cat, true);
            draw_btn({card_r - 108, ty + 1, card_r, ty + 31}, L"Revert Category", theme::kCard, theme::kMuted, 41, active_cat, true);
        }
        content_y += 46.0f;

        // Compact Hardware Telemetry + Safe Gaming Optimization Progress Strip
        int rec_tot = 0, rec_ok = 0;
        for (const auto& tv : items) {
            if (tv.is_optional || logic::should_skip_tweak_for_hardware(tv.id, sys_now.on_battery, sys_now.low_ram, sys_now.has_ssd)) continue;
            ++rec_tot;
            if (tv.state == TweakState::Applied || tv.state == TweakState::RebootNeeded) ++rec_ok;
        }
        float safe_ratio = logic::compute_progress_ratio(rec_ok, rec_tot);
        target_safe_ratio_ = safe_ratio;
        if (smooth_safe_ratio_ < 0.0f) smooth_safe_ratio_ = safe_ratio;
        else if (std::fabs(smooth_safe_ratio_ - target_safe_ratio_) > 0.002f) request_anim_frame();
        float disp_ratio = std::clamp(smooth_safe_ratio_, 0.0f, 1.0f);
        float hy = kTitleH + content_y - snapped_scroll_y;
        D2D1_RECT_F hw_rc{card_l, hy, card_r, hy + 46.0f};
        if (hw_rc.bottom >= kTitleH && hw_rc.top <= sz.height - bottom_bar_h) {
            fill_rrect(hw_rc, 8.0f, theme::kCard);
            draw_rrect(hw_rc, 8.0f, theme::kBorder);
            draw_text(sys_now.one_line(), font_small_mid_.ptr,
                      {hw_rc.left + 14.0f, hw_rc.top, hw_rc.right - 252.0f, hw_rc.bottom}, theme::kSubtleText);
            std::wstring plbl = L"Safe Gaming: " + std::to_wstring(rec_ok) + L" / " + std::to_wstring(rec_tot) +
                                L" (" + std::to_wstring(static_cast<int>(safe_ratio * 100.0f)) + L"%)";
            draw_text(plbl, font_small_mid_.ptr, {hw_rc.right - 242.0f, hw_rc.top + 4.0f, hw_rc.right - 14.0f, hw_rc.top + 24.0f}, theme::kText);
            D2D1_RECT_F pbg{hw_rc.right - 242.0f, hw_rc.top + 28.0f, hw_rc.right - 14.0f, hw_rc.top + 36.0f};
            fill_rrect(pbg, 4.0f, theme::kBg);
            draw_rrect(pbg, 4.0f, theme::kBorder);
            float fw = (pbg.right - pbg.left) * disp_ratio;
            if (fw > 2.0f) {
                fill_rrect({pbg.left, pbg.top, pbg.left + fw, pbg.bottom}, 4.0f, theme::kGreen);
                bool prog_gliding = (std::fabs(smooth_safe_ratio_ - target_safe_ratio_) > 0.004f) ||
                                    (now_ms >= batch_flash_start_ms_ && (now_ms - batch_flash_start_ms_) < 1300.0);
                if (prog_gliding) {
                    float sw = std::min(48.0f, fw * 0.45f);
                    float ph = static_cast<float>(std::fmod(now_ms, 850.0)) / 850.0f;
                    float sl = pbg.left + (fw - sw) * ph;
                    fill_rrect({sl, pbg.top, sl + sw, pbg.bottom}, 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.38f));
                }
            }
        }
        content_y += 56.0f;

        // Plain-English one-line sub-tab summary & trade-off tip
        std::wstring_view sub_sum = logic::subtab_plain_summary(selected_nav_, active_sub);
        if (!sub_sum.empty()) {
            float sy = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F sbar{card_l, sy, card_r, sy + 30.0f};
            if (sbar.bottom >= kTitleH && sbar.top <= sz.height - bottom_bar_h) {
                fill_rrect(sbar, 8.0f, theme::kBg);
                draw_rrect(sbar, 8.0f, theme::kBorder);
                fill_rrect({sbar.left + 2.0f, sbar.top + 6.0f, sbar.left + 5.0f, sbar.bottom - 6.0f}, 1.5f, theme::kGreen);
                draw_text(std::wstring(sub_sum), font_small_mid_.ptr,
                          {sbar.left + 12.0f, sbar.top, sbar.right - 12.0f, sbar.bottom}, theme::kSubtleText);
            }
            content_y += 38.0f;
        }

        size_t hidden_optional = 0;
        for (const auto& tv : items) {
            if (static_cast<int>(tv.category) != active_cat) continue;
            if (!advanced_mode_ && tv.is_optional) {
                ++hidden_optional;
                continue;
            }
            draw_tweak_card(tv);
        }
        if (hidden_optional > 0) {
            float hy2 = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F hrc{card_l, hy2, card_r, hy2 + 40.0f};
            if (hrc.bottom >= kTitleH && hrc.top <= sz.height - bottom_bar_h) {
                fill_rrect(hrc, 8.0f, theme::kBg);
                draw_rrect(hrc, 8.0f, theme::kBorder);
                draw_text(std::to_wstring(hidden_optional) + L" Caution/Optional tweak(s) hidden in Simple Mode.",
                          font_small_mid_.ptr, {hrc.left + 14.0f, hrc.top, hrc.right - 200.0f, hrc.bottom}, theme::kMuted);
                draw_btn({hrc.right - 190.0f, hrc.top + 6.0f, hrc.right - 10.0f, hrc.bottom - 6.0f},
                         L"Show in Advanced Mode", theme::kAmberBg, theme::kAmber, 66, 1, true);
            }
            content_y += 48.0f;
        }
    }
    // ==================== 2. SYSTEM TOOLS (Troubleshooter in Simple Mode; full 5-tab suite in Advanced Mode) ====================
    else if (selected_nav_ == kNavTools) {
        if (!advanced_mode_ && tools_sub_ != 3 && tools_sub_ != 4) tools_sub_ = 3;
        const size_t startup_cnt = engine_.startup_count();
        const size_t appx_cnt    = engine_.appx_count();
        const size_t task_cnt    = engine_.task_count();
        const size_t game_cnt    = engine_.game_count();
        auto startup_items = (tools_sub_ == 0) ? engine_.snapshot_startup() : std::vector<StartupEntry>{};
        auto appx_items    = (tools_sub_ == 1) ? engine_.snapshot_appx() : std::vector<AppxItem>{};
        auto task_items    = (tools_sub_ == 2) ? engine_.snapshot_tasks() : std::vector<ScheduledTaskItem>{};
        auto repair_items  = (tools_sub_ == 3) ? engine_.snapshot_troubleshooter() : std::vector<TroubleshootItem>{};
        auto game_items    = (tools_sub_ == 5) ? engine_.snapshot_games() : std::vector<GameEntry>{};
        if (!advanced_mode_) {
            if (tools_sub_ == 4) {
                float ty = kTitleH + content_y - snapped_scroll_y;
                if (ty + 36.0f >= kTitleH && ty <= sz.height - bottom_bar_h) {
                    draw_btn({card_l, ty, card_l + 190.0f, ty + 32.0f}, L"Back to Troubleshooter", theme::kCard, theme::kSubtleText, 39, 3, true);
                }
                content_y += 42.0f;
            }
        } else {
            float ly = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F hlth_rc{card_l, ly, card_r, ly + 42.0f};
            if (hlth_rc.bottom >= kTitleH && hlth_rc.top <= sz.height - bottom_bar_h) {
                fill_rrect(hlth_rc, 8.0f, theme::kBg);
                draw_rrect(hlth_rc, 8.0f, theme::kBorder);
                draw_text(sys_now.health_line(procs), font_small_mid_.ptr,
                          {hlth_rc.left + 14, hlth_rc.top, hlth_rc.right - 108, hlth_rc.bottom}, theme::kSubtleText);
                draw_btn({hlth_rc.right - 98, hlth_rc.top + 7, hlth_rc.right - 10, hlth_rc.bottom - 7},
                         L"Refresh", theme::kCard, theme::kSubtleText, 47, 0, true);
            }
            content_y += 52.0f;

            float ty = kTitleH + content_y - snapped_scroll_y;
            if (ty + 40.0f >= kTitleH && ty <= sz.height - bottom_bar_h) {
                float avail_w = card_r - card_l;
                float sw = std::clamp((avail_w - 5.0f * 6.0f) / 6.0f, 102.0f, 148.0f);
                float tx = card_l;
                for (int s = 0; s < 6; ++s) {
                    std::wstring slbl = kToolsSubLabels[s];
                    if (s == 0) slbl += L" (" + std::to_wstring(startup_cnt) + L")";
                    else if (s == 1 && appx_cnt > 0) slbl += L" (" + std::to_wstring(appx_cnt) + L")";
                    else if (s == 2 && task_cnt > 0) slbl += L" (" + std::to_wstring(task_cnt) + L")";
                    else if (s == 3) slbl += L" (" + std::to_wstring(repair_cnt) + L")";
                    else if (s == 5 && game_cnt > 0) slbl += L" (" + std::to_wstring(game_cnt) + L")";
                    bool sel = (tools_sub_ == s);
                    draw_btn({tx, ty, tx + sw, ty + 34.0f}, slbl,
                             sel ? (s == 3 ? theme::kAmberBg : theme::kBtnPrimary) : theme::kCard,
                             sel ? (s == 3 ? theme::kAmber : theme::kText) : theme::kMuted, 39, s, true);
                    tx += sw + 6.0f;
                }
            }
            content_y += 46.0f;
        }

        if (tools_sub_ == 0) {
            float by = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F banner{card_l, by, card_r, by + 72.0f};
            if (banner.bottom >= kTitleH && banner.top <= sz.height - bottom_bar_h) {
                fill_rrect(banner, 8.0f, theme::kCard);
                draw_rrect(banner, 8.0f, theme::kBorder);
                draw_text(L"Startup Manager (Autoruns - Task Manager Synced)", font_title_.ptr,
                          {banner.left + 14, banner.top + 8, banner.right - 340, banner.top + 30}, theme::kText);
                draw_text(L"Shows all startup apps & services (Vanguard, Defender & drivers tagged). Disable All Safe skips System/AC items.",
                          font_small_.ptr, {banner.left + 14, banner.top + 32, banner.right - 340, banner.bottom - 6}, theme::kMuted);
                draw_btn({banner.right - 328, banner.top + 20, banner.right - 208, banner.top + 50}, L"Disable All Safe", theme::kBtnPrimary, theme::kText, 17, 0, true);
                draw_btn({banner.right - 200, banner.top + 20, banner.right - 104, banner.top + 50}, L"Enable All", theme::kCard, theme::kText, 18, 0, true);
                draw_btn({banner.right - 96, banner.top + 20, banner.right - 14, banner.top + 50}, L"Refresh", theme::kBg, theme::kMuted, 19, 0, true);
            }
            content_y += 82.0f;

            int last_kind = -1;
            const float scard_h = 66.0f;
            for (const auto& se : startup_items) {
                int kind_grp = se.is_service ? 1 : 0;
                if (kind_grp != last_kind) {
                    last_kind = kind_grp;
                    if (content_y > 190.0f) content_y += 6.0f;
                    float hy = kTitleH + content_y - snapped_scroll_y;
                    if (hy + 26.0f >= kTitleH && hy <= sz.height - bottom_bar_h) {
                        draw_text(se.is_service ? L"Auto-Start Services" : L"Startup Apps (Registry Run)",
                                  font_title_.ptr, {card_l + 2, hy, card_r, hy + 24.0f}, theme::kText);
                    }
                    content_y += 28.0f;
                }
                float y = kTitleH + content_y - snapped_scroll_y;
                D2D1_RECT_F cr{card_l, y, card_r, y + scard_h};
                if (cr.bottom >= kTitleH && cr.top <= sz.height - bottom_bar_h) {
                    fill_rrect(cr, 8.0f, theme::kCard);
                    draw_rrect(cr, 8.0f, theme::kBorder);
                    float text_r = se.is_protected ? (cr.right - 384.0f) : (cr.right - 290.0f);
                    draw_text(se.name, font_title_.ptr, {cr.left + 14, cr.top + 6, text_r, cr.top + 30}, theme::kText);
                    draw_text(se.detail, font_small_mid_.ptr, {cr.left + 14, cr.top + 32, text_r, cr.top + 56}, theme::kMuted);

                    if (se.is_protected) {
                        D2D1_RECT_F prot_rc{cr.right - 376, cr.top + 19, cr.right - 288, cr.top + 43};
                        fill_rrect(prot_rc, 5.0f, theme::kRedBg);
                        draw_rrect(prot_rc, 5.0f, theme::kRed);
                        draw_text(L"System / AC", font_badge_.ptr, prot_rc, theme::kRed);
                    }
                    D2D1_RECT_F loc_rc{cr.right - 280, cr.top + 19, cr.right - 196, cr.top + 43};
                    fill_rrect(loc_rc, 5.0f, theme::kBg);
                    draw_rrect(loc_rc, 5.0f, theme::kBorder);
                    draw_text(se.location, font_badge_.ptr, loc_rc, theme::kMuted);

                    D2D1_RECT_F st_rc{cr.right - 188, cr.top + 19, cr.right - 108, cr.top + 43};
                    D2D1_COLOR_F st_col = se.enabled ? theme::kAmber : theme::kText;
                    draw_rrect(st_rc, 5.0f, st_col);
                    draw_text(se.enabled ? L"Enabled" : L"Disabled", font_badge_.ptr, st_rc, st_col);

                    if (se.enabled) {
                        draw_btn({cr.right - 98, cr.top + 17, cr.right - 14, cr.top + 47}, L"Disable", se.is_protected ? theme::kBg : theme::kBtnPrimary, se.is_protected ? theme::kAmber : theme::kText, 15, static_cast<int>(se.index), true);
                    } else {
                        draw_btn({cr.right - 98, cr.top + 17, cr.right - 14, cr.top + 47}, L"Enable", theme::kBg, theme::kText, 16, static_cast<int>(se.index), true);
                    }
                }
                content_y += scard_h + 8.0f;
            }
        } else if (tools_sub_ == 1) {
            float by = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F banner{card_l, by, card_r, by + 58.0f};
            if (banner.bottom >= kTitleH && banner.top <= sz.height - bottom_bar_h) {
                fill_rrect(banner, 8.0f, theme::kCard);
                draw_rrect(banner, 8.0f, theme::kBorder);
                draw_text(L"Installed AppX Package Browser (Individual Uninstaller)", font_title_.ptr,
                          {banner.left + 14, banner.top + 6, banner.right - 130, banner.top + 28}, theme::kText);
                draw_text(L"Selectively remove any individual Microsoft Store / inbox package. Core Store & Gaming frameworks are tagged Protected.",
                          font_small_mid_.ptr, {banner.left + 14, banner.top + 30, banner.right - 130, banner.bottom - 6}, theme::kMuted);
                draw_btn({banner.right - 110, banner.top + 14, banner.right - 14, banner.top + 44}, L"Rescan", theme::kCard, theme::kText, 26, 0, true);
            }
            content_y += 68.0f;

            const float acard_h = 56.0f;
            for (const auto& ap : appx_items) {
                float y = kTitleH + content_y - snapped_scroll_y;
                D2D1_RECT_F cr{card_l, y, card_r, y + acard_h};
                if (cr.bottom >= kTitleH && cr.top <= sz.height - bottom_bar_h) {
                    fill_rrect(cr, 8.0f, theme::kCard);
                    draw_rrect(cr, 8.0f, theme::kBorder);
                    draw_text(ap.name, font_title_.ptr, {cr.left + 14, cr.top + 4, cr.right - 220, cr.top + 26}, theme::kText);
                    draw_text(ap.full_name, font_small_mid_.ptr, {cr.left + 14, cr.top + 28, cr.right - 220, cr.top + 50}, theme::kMuted);
                    if (ap.is_protected) {
                        D2D1_RECT_F pr{cr.right - 210, cr.top + 16, cr.right - 116, cr.top + 40};
                        fill_rrect(pr, 5.0f, theme::kRedBg);
                        draw_rrect(pr, 5.0f, theme::kRed);
                        draw_text(L"Protected", font_badge_.ptr, pr, theme::kRed);
                    }
                    draw_btn({cr.right - 106, cr.top + 13, cr.right - 14, cr.top + 43},
                             L"Uninstall", ap.is_protected ? theme::kBg : theme::kRedBg,
                             ap.is_protected ? theme::kMuted : theme::kRed, 25, static_cast<int>(ap.index), true);
                }
                content_y += acard_h + 7.0f;
            }
        } else if (tools_sub_ == 2) {
            float by = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F banner{card_l, by, card_r, by + 58.0f};
            if (banner.bottom >= kTitleH && banner.top <= sz.height - bottom_bar_h) {
                fill_rrect(banner, 8.0f, theme::kCard);
                draw_rrect(banner, 8.0f, theme::kBorder);
                draw_text(L"Scheduled Task Manager (Updaters, Telemetry & Maintenance)", font_title_.ptr,
                          {banner.left + 14, banner.top + 6, banner.right - 130, banner.top + 28}, theme::kText);
                draw_text(L"Inspect and toggle individual third-party updater tasks (root folder) and Windows telemetry/diagnostic tasks via ITaskService.",
                          font_small_mid_.ptr, {banner.left + 14, banner.top + 30, banner.right - 130, banner.bottom - 6}, theme::kMuted);
                draw_btn({banner.right - 110, banner.top + 14, banner.right - 14, banner.top + 44}, L"Rescan", theme::kCard, theme::kText, 29, 0, true);
            }
            content_y += 68.0f;

            const float tcard_h = 56.0f;
            for (const auto& tk : task_items) {
                float y = kTitleH + content_y - snapped_scroll_y;
                D2D1_RECT_F cr{card_l, y, card_r, y + tcard_h};
                if (cr.bottom >= kTitleH && cr.top <= sz.height - bottom_bar_h) {
                    fill_rrect(cr, 8.0f, theme::kCard);
                    draw_rrect(cr, 8.0f, theme::kBorder);
                    draw_text(tk.name, font_title_.ptr, {cr.left + 14, cr.top + 4, cr.right - 210, cr.top + 26}, theme::kText);
                    draw_text(tk.folder, font_small_mid_.ptr, {cr.left + 14, cr.top + 28, cr.right - 210, cr.top + 50}, theme::kMuted);

                    D2D1_RECT_F st_rc{cr.right - 196, cr.top + 16, cr.right - 112, cr.top + 40};
                    D2D1_COLOR_F st_col = tk.enabled ? theme::kAmber : theme::kText;
                    draw_rrect(st_rc, 5.0f, st_col);
                    draw_text(tk.enabled ? L"Enabled" : L"Disabled", font_badge_.ptr, st_rc, st_col);

                    if (tk.enabled) {
                        draw_btn({cr.right - 102, cr.top + 13, cr.right - 14, cr.top + 43}, L"Disable", theme::kBtnPrimary, theme::kText, 27, static_cast<int>(tk.index), true);
                    } else {
                        draw_btn({cr.right - 102, cr.top + 13, cr.right - 14, cr.top + 43}, L"Enable", theme::kBg, theme::kText, 28, static_cast<int>(tk.index), true);
                    }
                }
                content_y += tcard_h + 7.0f;
            }
        } else if (tools_sub_ == 3) {
            float by = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F banner{card_l, by, card_r, by + 72.0f};
            if (banner.bottom >= kTitleH && banner.top <= sz.height - bottom_bar_h) {
                fill_rrect(banner, 8.0f, theme::kAmberBg);
                draw_rrect(banner, 8.0f, theme::kAmber);
                draw_text(L"Troubleshooter & One-Click App / Windows Repair", font_title_.ptr,
                          {banner.left + 14, banner.top + 8, banner.right - 340, banner.top + 30}, theme::kAmber);
                draw_text(L"Something stopped working after tweaking? Run a targeted repair below, open Windows System Restore, or revert all tweaks.",
                          font_small_.ptr, {banner.left + 14, banner.top + 32, banner.right - 340, banner.bottom - 6}, theme::kMuted);
                draw_btn({banner.right - 326, banner.top + 20, banner.right - 166, banner.top + 50},
                         L"Open System Restore", theme::kCard, theme::kText, 44, 0, true);
                draw_btn({banner.right - 158, banner.top + 20, banner.right - 14, banner.top + 50},
                         L"Emergency Revert All", theme::kRedBg, theme::kRed, 6, 0, true);
            }
            content_y += 82.0f;

            // Symptom Category Filter Chips + Quick Search Box
            float rfy = kTitleH + content_y - snapped_scroll_y;
            if (rfy + 34.0f >= kTitleH && rfy <= sz.height - bottom_bar_h) {
                float fx = card_l;
                const float chip_ws[5] = {44.0f, 128.0f, 134.0f, 128.0f, 120.0f};
                for (int fi = 0; fi < 5; ++fi) {
                    bool sel = (repair_filter_ == fi);
                    draw_btn({fx, rfy, fx + chip_ws[fi], rfy + 30.0f}, kRepairFilterLabels[fi],
                             sel ? theme::kGreenBg : theme::kCard,
                             sel ? theme::kGreen : theme::kMuted, 70, fi, true);
                    fx += chip_ws[fi] + 5.0f;
                }
                D2D1_RECT_F rbox{fx + 2.0f, rfy, card_r, rfy + 30.0f};
                if (rbox.right - rbox.left >= 100.0f) {
                    fill_rrect(rbox, 8.0f, theme::kBg);
                    draw_rrect(rbox, 8.0f, (repair_search_focused_ || !repair_query_.empty()) ? theme::kGreen : theme::kBorderStrong);
                    std::wstring rtxt = repair_query_.empty()
                        ? (repair_search_focused_ ? L"|" : L"Filter fixes...")
                        : (repair_query_ + (repair_search_focused_ ? L"|" : L""));
                    draw_text(rtxt, font_small_mid_.ptr, {rbox.left + 8.0f, rbox.top, rbox.right - 24.0f, rbox.bottom},
                              repair_query_.empty() ? theme::kMuted : theme::kText);
                    auto clipped_rb = logic::clip_rect_vertical({rbox.left, rbox.top, rbox.right, rbox.bottom}, kTitleH + 1.0f, sz.height - bottom_bar_h - 1.0f);
                    if (clipped_rb) {
                        hits_.push_back({{clipped_rb->left, clipped_rb->top, clipped_rb->right, clipped_rb->bottom}, 71, 0});
                    }
                    if (!repair_query_.empty()) {
                        draw_btn({rbox.right - 22.0f, rbox.top + 4.0f, rbox.right - 4.0f, rbox.bottom - 4.0f},
                                 L"x", theme::kCard, theme::kMuted, 72, 0, true);
                    }
                }
            }
            content_y += 40.0f;

            const float rcard_h = 112.0f;
            size_t shown_repairs = 0;
            for (const auto& rp : repair_items) {
                if (!logic::matches_repair_filter(rp.id, rp.title, rp.symptom, rp.fix_detail, repair_filter_, repair_query_)) {
                    continue;
                }
                ++shown_repairs;
                float y = kTitleH + content_y - snapped_scroll_y;
                D2D1_RECT_F cr{card_l, y, card_r, y + rcard_h};
                if (cr.bottom >= kTitleH && cr.top <= sz.height - bottom_bar_h) {
                    const int ridx = static_cast<int>(rp.index);
                    const int hover_id = -1000 - ridx;
                    const bool is_running = (cur_active_repair == ridx);
                    const auto rsweep = (flash_repair_idx_ == ridx)
                                            ? logic::compute_completion_sweep(now_ms - repair_flash_start_ms_, 1100.0)
                                            : logic::CompletionSweep{};
                    const bool is_fixed = (completed_repairs_.find(ridx) != completed_repairs_.end());

                    bool rhot = !modal_open && pt_in_rect(mouse_dip_, cr);
                    if (rhot) hovered_card_idx_ = hover_id;
                    float rht = 0.0f;
                    if (auto it = card_hover_alphas_.find(hover_id); it != card_hover_alphas_.end()) rht = it->second;

                    D2D1_COLOR_F rbg = lerp_color(theme::kCard, theme::kCardHover, rht * 0.7f);
                    D2D1_COLOR_F rborder = lerp_color(theme::kBorder, theme::kBorderStrong, rht);
                    D2D1_COLOR_F rrail = is_fixed ? theme::kGreen : (rp.reboot_recommended ? theme::kAmber : theme::kBorderStrong);
                    D2D1_COLOR_F rglow = last_repair_ok_.load() ? theme::kGreen : theme::kRed;

                    if (is_running) {
                        float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(std::fmod(now_ms, 850.0)) * 0.00739f);
                        rbg = theme::kCardHover;
                        rborder = D2D1::ColorF(theme::kAmber.r, theme::kAmber.g, theme::kAmber.b, 0.45f + 0.55f * pulse);
                        rrail = theme::kAmber;
                    } else if (rsweep.active) {
                        rbg = lerp_color(theme::kCard, theme::kCardHover, 0.35f + 0.65f * rsweep.border_alpha);
                        rborder = lerp_color(theme::kBorder, rglow, 0.25f + 0.75f * rsweep.border_alpha);
                    }

                    fill_rrect(cr, 10.0f, rbg);
                    brush_->SetColor(theme::kTopHighlight);
                    rt_->DrawLine({cr.left + 10.0f, cr.top + 1.5f}, {cr.right - 10.0f, cr.top + 1.5f}, brush_.ptr, 1.0f);

                    float rw = logic::lerp_float(3.0f, 4.0f, rht);
                    fill_rrect({cr.left + 2.0f, cr.top + 12.0f, cr.left + 2.0f + rw, cr.bottom - 12.0f}, rw * 0.5f, rrail);

                    if (is_running) {
                        float cw = cr.right - cr.left - 16.0f;
                        float scan_w = cw * 0.28f;
                        float phase = static_cast<float>(std::fmod(now_ms, 950.0)) / 950.0f;
                        float sl = (cr.left + 8.0f) + (cw + scan_w) * phase - scan_w;
                        float cl = std::max(cr.left + 8.0f, sl);
                        float crx = std::min(cr.right - 8.0f, sl + scan_w);
                        if (crx > cl) {
                            fill_rrect({cl, cr.top + 2.0f, crx, cr.bottom - 2.0f}, 6.0f,
                                       D2D1::ColorF(theme::kAmber.r, theme::kAmber.g, theme::kAmber.b, 0.12f));
                            fill_rrect({cl, cr.top + 1.0f, crx, cr.top + 3.0f}, 1.0f, theme::kAmber);
                        }
                    } else if (rsweep.active && rsweep.sweep_alpha > 0.01f) {
                        float cw = cr.right - cr.left - 16.0f;
                        float beam_w = cw * 0.30f;
                        float bl = (cr.left + 8.0f) + (cw + beam_w) * rsweep.sweep_pos - beam_w;
                        float cl = std::max(cr.left + 8.0f, bl);
                        float crx = std::min(cr.right - 8.0f, bl + beam_w);
                        if (crx > cl) {
                            fill_rrect({cl, cr.top + 2.0f, crx, cr.bottom - 2.0f}, 6.0f,
                                       D2D1::ColorF(rglow.r, rglow.g, rglow.b, rsweep.sweep_alpha * 0.36f));
                            fill_rrect({cl, cr.top + 1.0f, crx, cr.top + 3.0f}, 1.0f,
                                       D2D1::ColorF(rglow.r, rglow.g, rglow.b, rsweep.sweep_alpha * 1.2f));
                        }
                    }

                    brush_->SetColor(rborder);
                    rt_->DrawRoundedRectangle(D2D1::RoundedRect({cr.left + 0.5f, cr.top + 0.5f, cr.right - 0.5f, cr.bottom - 0.5f}, 10.0f, 10.0f),
                                      brush_.ptr, (is_running || rsweep.active) ? 1.5f : 1.0f);


                    draw_text(rp.title, font_title_.ptr, {cr.left + 18, cr.top + 8, cr.right - 234, cr.top + 32}, theme::kText);
                    draw_text(rp.symptom, font_small_.ptr, {cr.left + 18, cr.top + 34, cr.right - 234, cr.top + 69}, theme::kMuted);
                    draw_text(L"Fix: " + rp.fix_detail, font_small_.ptr, {cr.left + 18, cr.top + 71, cr.right - 234, cr.top + 106}, theme::kSubtleText);

                    if (is_fixed && !is_running) {
                        D2D1_RECT_F fb{cr.right - 222, cr.top + 43, cr.right - 120, cr.top + 67};
                        fill_rrect(fb, 6.0f, theme::kGreenBg);
                        draw_rrect(fb, 6.0f, theme::kGreen);
                        float chk_t = rsweep.active ? std::clamp(static_cast<float>((now_ms - repair_flash_start_ms_) / 360.0), 0.0f, 1.0f) : 1.0f;
                        draw_animated_checkmark({fb.left + 14.0f, (fb.top + fb.bottom) * 0.5f}, 10.0f, chk_t, theme::kGreen, 1.8f);
                        draw_text(L"FIXED", font_badge_.ptr, {fb.left + 18.0f, fb.top, fb.right - 4.0f, fb.bottom}, theme::kGreen);
                    } else if (rp.reboot_recommended) {
                        D2D1_RECT_F rb{cr.right - 222, cr.top + 43, cr.right - 120, cr.top + 67};
                        fill_rrect(rb, 6.0f, theme::kAmberBg);
                        draw_rrect(rb, 6.0f, theme::kAmber);
                        draw_text(L"Reboot Rec.", font_badge_.ptr, rb, theme::kAmber);
                    }
                    draw_btn({cr.right - 112, cr.top + 38, cr.right - 14, cr.top + 72},
                             is_running ? L"Fixing..." : (is_fixed ? L"Re-Run" : L"Run Fix"),
                             is_fixed ? theme::kGreenBg : theme::kBtnPrimary,
                             is_fixed ? theme::kGreen : theme::kText, 43, ridx, true);
                }
                content_y += rcard_h + 10.0f;
            }
            if (shown_repairs == 0) {
                float ey = kTitleH + content_y - snapped_scroll_y;
                if (ey + 30.0f >= kTitleH && ey <= sz.height - bottom_bar_h) {
                    draw_text(L"No repairs match that filter. Click 'All' or clear the search box.",
                              font_body_.ptr, {card_l + 4.0f, ey, card_r, ey + 30.0f}, theme::kMuted);
                }
                content_y += 38.0f;
            }
        } else if (tools_sub_ == 4) {
            // 0. Display Refresh Rate, Hardware Bottlenecks (SMBIOS RAM + VBS/HVCI), Anti-Cheat & Game Drive Health Card
            float dy = kTitleH + content_y - snapped_scroll_y;
            float diag_h = sys_now.game_drives.empty() ? 102.0f : 128.0f;
            D2D1_RECT_F dg_rc{card_l, dy, card_r, dy + diag_h};
            if (dg_rc.bottom >= kTitleH && dg_rc.top <= sz.height - bottom_bar_h) {
                fill_rrect(dg_rc, 10.0f, theme::kCard);
                draw_rrect(dg_rc, 10.0f, sys_now.monitor.needs_fix() ? theme::kAmber : theme::kBorder);
                std::wstring disp_lbl = (sys_now.monitor.current_hz > 0)
                    ? (L"Display: " + std::to_wstring(sys_now.monitor.width) + L"x" + std::to_wstring(sys_now.monitor.height) +
                       L" @ " + std::to_wstring(sys_now.monitor.current_hz) + L" Hz (Max " + std::to_wstring(sys_now.monitor.max_hz) + L" Hz)")
                    : L"Display: Standard Monitor";
                draw_text(disp_lbl, font_title_.ptr, {dg_rc.left + 16, dg_rc.top + 8, dg_rc.right - 210, dg_rc.top + 32}, theme::kText);
                std::wstring ac_line = L"Anti-Cheat Detected: " + sys_now.anti_cheat.summary_line();
                draw_text(ac_line, font_small_mid_.ptr, {dg_rc.left + 16, dg_rc.top + 34, dg_rc.right - 210, dg_rc.top + 54},
                          sys_now.anti_cheat.any() ? theme::kSubtleText : theme::kMuted);

                std::wstring hw_chk = L"Memory & Kernel: " + logic::format_smbios_ram_summary(sys_now.ram_hw) +
                                      L"   |   VBS/HVCI: " + (sys_now.vbs_hvci_enabled ? L"ON (Security Overhead)" : L"OFF");
                bool hw_warn = sys_now.ram_hw.single_channel || sys_now.ram_hw.xmp_likely_off;
                draw_text(hw_chk, font_small_mid_.ptr, {dg_rc.left + 16, dg_rc.top + 58, dg_rc.right - 16, dg_rc.top + 80},
                          hw_warn ? theme::kAmber : theme::kSubtleText);

                if (!sys_now.game_drives.empty()) {
                    std::wstring drv_line = L"Game Drives: ";
                    bool any_warn = false;
                    for (size_t di = 0; di < sys_now.game_drives.size(); ++di) {
                        const auto& d = sys_now.game_drives[di];
                        if (di > 0) drv_line += L"   |   ";
                        drv_line += d.drive_root + L" " + (d.is_ssd ? L"SSD" : L"HDD (!)") +
                                    L" " + std::to_wstring(d.free_gb) + L"/" + std::to_wstring(d.total_gb) +
                                    L" GB free (" + std::to_wstring(d.free_pct) + L"%)";
                        if (d.has_warning()) { drv_line += L" [Low/HDD]"; any_warn = true; }
                    }
                    draw_text(drv_line, font_small_mid_.ptr, {dg_rc.left + 16, dg_rc.top + 84, dg_rc.right - 16, dg_rc.bottom - 8},
                              any_warn ? theme::kAmber : theme::kGreen);
                }

                if (sys_now.monitor.needs_fix()) {
                    draw_btn({dg_rc.right - 196, dg_rc.top + 14, dg_rc.right - 14, dg_rc.top + 48},
                             L"Set Max " + std::to_wstring(sys_now.monitor.max_hz) + L" Hz",
                             theme::kGreenBg, theme::kGreen, 76, 0, true);
                } else {
                    draw_btn({dg_rc.right - 196, dg_rc.top + 14, dg_rc.right - 14, dg_rc.top + 48},
                             L"Refresh Rate Optimal", theme::kBg, theme::kGreen, 76, 0, true);
                }
            }
            content_y += diag_h + 10.0f;

            // 1. GPU Shader Cache & Crash-Dump Cleaner card
            float sy = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F sc_rc{card_l, sy, card_r, sy + 76.0f};
            if (sc_rc.bottom >= kTitleH && sc_rc.top <= sz.height - bottom_bar_h) {
                fill_rrect(sc_rc, 10.0f, theme::kCard);
                draw_rrect(sc_rc, 10.0f, theme::kBorder);
                draw_text(L"GPU Shader Cache & Crash-Dump Cleaner", font_title_.ptr,
                          {sc_rc.left + 16, sc_rc.top + 8, sc_rc.right - 220, sc_rc.top + 32}, theme::kText);
                std::wstring last_sc = engine_.last_shader_clean_summary();
                std::wstring prev_sc = engine_.shader_cache_preview_summary();
                std::wstring sc_line = !last_sc.empty()
                    ? last_sc
                    : (!prev_sc.empty()
                           ? prev_sc
                           : L"Wipes stale NVIDIA (DXCache/GLCache), AMD (DxCache/GLCache), DirectX D3DSCache, and Windows crash dumps.");
                draw_text(sc_line,
                          font_small_.ptr, {sc_rc.left + 16, sc_rc.top + 36, sc_rc.right - 220, sc_rc.bottom - 8},
                          last_sc.empty() ? theme::kMuted : theme::kGreen);
                draw_btn({sc_rc.right - 204, sc_rc.top + 21, sc_rc.right - 14, sc_rc.top + 55},
                         L"Clean Shader Cache & Dumps", theme::kBtnPrimary, theme::kText, 57, 0, true);
            }
            content_y += 86.0f;

            // 2. Live Ping & Jitter Monitor card with vector RTT sparkline
            float py = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F pm_rc{card_l, py, card_r, py + 158.0f};
            if (pm_rc.bottom >= kTitleH && pm_rc.top <= sz.height - bottom_bar_h) {
                fill_rrect(pm_rc, 10.0f, theme::kCard);
                draw_rrect(pm_rc, 10.0f, theme::kBorder);
                draw_text(L"Live Ping & Jitter Monitor (ICMP)", font_title_.ptr,
                          {pm_rc.left + 16, pm_rc.top + 8, pm_rc.right - 16, pm_rc.top + 32}, theme::kText);

                float px = pm_rc.left + 16;
                for (int pi = 0; pi < 4; ++pi) {
                    draw_btn({px, pm_rc.top + 38, px + 88, pm_rc.top + 68},
                             kPingPresets[pi].label, theme::kBg, theme::kSubtleText, 58, pi, true);
                    px += 94.0f;
                }

                D2D1_RECT_F pbox{px + 4.0f, pm_rc.top + 38, pm_rc.right - 114, pm_rc.top + 68};
                if (pbox.right - pbox.left >= 90.0f) {
                    fill_rrect(pbox, 6.0f, theme::kBg);
                    draw_rrect(pbox, 6.0f, ping_host_focused_ ? theme::kGreen : theme::kBorderStrong);
                    std::wstring ptxt = ping_host_input_.empty()
                        ? (ping_host_focused_ ? L"|" : L"Custom IP/host...")
                        : (ping_host_input_ + (ping_host_focused_ ? L"|" : L""));
                    draw_text(ptxt, font_small_mid_.ptr, {pbox.left + 8, pbox.top, pbox.right - 8, pbox.bottom},
                              ping_host_input_.empty() ? theme::kMuted : theme::kText);
                    auto clipped_pb = logic::clip_rect_vertical({pbox.left, pbox.top, pbox.right, pbox.bottom}, kTitleH + 1.0f, sz.height - bottom_bar_h - 1.0f);
                    if (clipped_pb) {
                        D2D1_RECT_F pb_hit{clipped_pb->left, clipped_pb->top, clipped_pb->right, clipped_pb->bottom};
                        hits_.push_back({pb_hit, 59, 0});
                    }
                }
                draw_btn({pm_rc.right - 106, pm_rc.top + 38, pm_rc.right - 14, pm_rc.top + 68},
                         L"Ping Now", theme::kGreenBg, theme::kGreen, 60, 0, true);

                auto pr = engine_.last_ping_result();
                D2D1_COLOR_F pcol = theme::kMuted;
                std::wstring pline = L"Pick a region preset or enter a custom IP/host to test live RTT, jitter, and packet loss.";
                if (!pr.summary_line.empty()) {
                    pline = pr.summary_line;
                    if (pr.stats.received == 0 || pr.stats.loss_pct >= 25) pcol = theme::kRed;
                    else if (pr.stats.avg_ms > 80 || pr.stats.jitter_ms > 10.0) pcol = theme::kAmber;
                    else pcol = theme::kGreen;
                }
                draw_text(pline, font_small_mid_.ptr, {pm_rc.left + 16, pm_rc.top + 76, pm_rc.right - 16, pm_rc.top + 98}, pcol);

                auto ping_hist = engine_.snapshot_ping_history();
                draw_sparkline({pm_rc.left + 16, pm_rc.top + 104, pm_rc.right - 16, pm_rc.bottom - 12},
                               ping_hist, (pcol.r == theme::kMuted.r && pcol.g == theme::kMuted.g) ? theme::kGreen : pcol,
                               0.0f, 30.0f);
            }
            content_y += 168.0f;

            // 3. Top Background RAM Inspector with live RAM usage sparkline
            auto top_procs = engine_.snapshot_top_processes();
            auto ram_hist = engine_.snapshot_ram_history();
            float ry = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F rh_rc{card_l, ry, card_r, ry + 94.0f};
            if (rh_rc.bottom >= kTitleH && rh_rc.top <= sz.height - bottom_bar_h) {
                fill_rrect(rh_rc, 10.0f, theme::kCard);
                draw_rrect(rh_rc, 10.0f, theme::kBorder);
                std::wstring ram_hdr = L"Top Background RAM Inspector  -  " +
                                       std::to_wstring(sys_now.ram_used_mb) + L"/" + std::to_wstring(sys_now.ram_total_mb) +
                                       L" MB (" + std::to_wstring(sys_now.ram_load_pct) + L"% load)";
                draw_text(ram_hdr, font_body_mid_.ptr,
                          {rh_rc.left + 14, rh_rc.top + 8, rh_rc.right - 362, rh_rc.top + 36}, theme::kText);
                draw_btn({rh_rc.right - 354, rh_rc.top + 8, rh_rc.right - 236, rh_rc.top + 36},
                         L"Throttle Hogs", theme::kGreenBg, theme::kGreen, 95, 0, true);
                draw_btn({rh_rc.right - 228, rh_rc.top + 8, rh_rc.right - 124, rh_rc.top + 36},
                         L"Restore Prio", theme::kBg, theme::kSubtleText, 96, 0, true);
                draw_btn({rh_rc.right - 116, rh_rc.top + 8, rh_rc.right - 12, rh_rc.top + 36},
                         L"Refresh List", theme::kBtnPrimary, theme::kText, 61, 0, true);
                D2D1_COLOR_F rcol = (sys_now.ram_load_pct >= 85) ? theme::kRed
                                  : (sys_now.ram_load_pct >= 70 ? theme::kAmber : theme::kGreen);
                draw_sparkline({rh_rc.left + 14, rh_rc.top + 44, rh_rc.right - 14, rh_rc.bottom - 10},
                               ram_hist, rcol, 0.0f, 100.0f);
            }
            content_y += 102.0f;

            if (top_procs.empty()) {
                float ey = kTitleH + content_y - snapped_scroll_y;
                if (ey + 28.0f >= kTitleH && ey <= sz.height - bottom_bar_h) {
                    draw_text(L"Click 'Refresh List' to scan top non-system background processes sorted by RAM.",
                              font_small_.ptr, {card_l + 4, ey, card_r, ey + 28.0f}, theme::kMuted);
                }
                content_y += 32.0f;
            } else {
                for (size_t pi = 0; pi < top_procs.size(); ++pi) {
                    const auto& proc = top_procs[pi];
                    float cy = kTitleH + content_y - snapped_scroll_y;
                    D2D1_RECT_F cr{card_l, cy, card_r, cy + 48.0f};
                    if (cr.bottom >= kTitleH && cr.top <= sz.height - bottom_bar_h) {
                        fill_rrect(cr, 8.0f, theme::kCard);
                        draw_rrect(cr, 8.0f, theme::kBorder);
                        draw_text(proc.name, font_body_mid_.ptr, {cr.left + 14, cr.top, cr.right - 388, cr.bottom}, theme::kText);
                        std::wstring info = std::to_wstring(proc.ram_mb) + L" MB  |  PID " + std::to_wstring(proc.pid) +
                                            (proc.priority_class == BELOW_NORMAL_PRIORITY_CLASS ? L"  |  Eco/Low" : L"");
                        draw_text(info, font_small_mid_.ptr, {cr.right - 380, cr.top, cr.right - 190, cr.bottom}, theme::kSubtleText);
                        draw_btn({cr.right - 182, cr.top + 9, cr.right - 88, cr.bottom - 9},
                                 L"Lower Prio", theme::kBg, theme::kSubtleText, 62, static_cast<int>(pi), true);
                        draw_btn({cr.right - 80, cr.top + 9, cr.right - 12, cr.bottom - 9},
                                 L"End", theme::kRedBg, theme::kRed, 63, static_cast<int>(pi), true);
                    }
                    content_y += 54.0f;
                }
            }
        } else if (tools_sub_ == 5) {
            float gy = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F gh_rc{card_l, gy, card_r, gy + 58.0f};
            if (gh_rc.bottom >= kTitleH && gh_rc.top <= sz.height - bottom_bar_h) {
                fill_rrect(gh_rc, 10.0f, theme::kCard);
                draw_rrect(gh_rc, 10.0f, theme::kBorder);
                draw_text(L"Per-Game Optimizer (Steam, Epic, Riot, GOG, Xbox & Custom)", font_title_.ptr,
                          {gh_rc.left + 16, gh_rc.top + 8, gh_rc.right - 290, gh_rc.top + 32}, theme::kText);
                draw_text(L"Boost Game, High-Perf GPU, IFEO High CPU, FSO, and Defender exclusions per game.",
                          font_small_mid_.ptr, {gh_rc.left + 16, gh_rc.top + 32, gh_rc.right - 290, gh_rc.bottom - 6}, theme::kMuted);
                draw_btn({gh_rc.right - 280, gh_rc.top + 13, gh_rc.right - 148, gh_rc.top + 45},
                         L"Add Custom .exe", theme::kBg, theme::kText, 88, 0, true);
                draw_btn({gh_rc.right - 140, gh_rc.top + 13, gh_rc.right - 14, gh_rc.top + 45},
                         L"Scan Games", theme::kBtnPrimary, theme::kText, 79, 0, true);
            }
            content_y += 68.0f;

            if (game_items.empty()) {
                float ey = kTitleH + content_y - snapped_scroll_y;
                if (ey + 30.0f >= kTitleH && ey <= sz.height - bottom_bar_h) {
                    draw_text(L"No games scanned yet. Click 'Scan Games' or 'Add Custom .exe' to configure individual titles.",
                              font_small_.ptr, {card_l + 4, ey, card_r, ey + 28.0f}, theme::kMuted);
                }
                content_y += 34.0f;
            } else {
                for (size_t gi = 0; gi < game_items.size(); ++gi) {
                    const auto& g = game_items[gi];
                    float cy = kTitleH + content_y - snapped_scroll_y;
                    D2D1_RECT_F cr{card_l, cy, card_r, cy + 88.0f};
                    if (cr.bottom >= kTitleH && cr.top <= sz.height - bottom_bar_h) {
                        fill_rrect(cr, 9.0f, theme::kCard);
                        draw_rrect(cr, 9.0f, theme::kBorder);
                        draw_text(g.name + L"  [" + g.launcher + L"]", font_title_.ptr,
                                  {cr.left + 14, cr.top + 8, cr.right - 160, cr.top + 30}, theme::kText);
                        draw_text(g.exe_name, font_small_mid_.ptr,
                                  {cr.left + 14, cr.top + 30, cr.right - 160, cr.top + 48}, theme::kMuted);
                        draw_btn({cr.right - 146, cr.top + 10, cr.right - 14, cr.top + 42},
                                 L"Boost Game", theme::kGreenBg, theme::kGreen, 97, static_cast<int>(gi), true);

                        const float by1 = cr.bottom - 34.0f;
                        const float by2 = cr.bottom - 8.0f;
                        draw_btn({cr.left + 14, by1, cr.left + 150, by2},
                                 g.high_perf_gpu ? L"High-Perf GPU: ON" : L"High-Perf GPU: OFF",
                                 g.high_perf_gpu ? theme::kGreenBg : theme::kBg,
                                 g.high_perf_gpu ? theme::kGreen : theme::kMuted, 80, static_cast<int>(gi), true);
                        draw_btn({cr.left + 158, by1, cr.left + 272, by2},
                                 g.high_cpu_prio ? L"High CPU: ON" : L"High CPU: OFF",
                                 g.high_cpu_prio ? theme::kGreenBg : theme::kBg,
                                 g.high_cpu_prio ? theme::kGreen : theme::kMuted, 81, static_cast<int>(gi), true);
                        draw_btn({cr.left + 280, by1, cr.left + 404, by2},
                                 g.disable_fso ? L"Disable FSO: ON" : L"Disable FSO: OFF",
                                 g.disable_fso ? theme::kGreenBg : theme::kBg,
                                 g.disable_fso ? theme::kGreen : theme::kMuted, 89, static_cast<int>(gi), true);
                        draw_btn({cr.left + 412, by1, cr.left + 558, by2},
                                 g.defender_excluded ? L"Defender Excl: ON" : L"Defender Excl: OFF",
                                 g.defender_excluded ? theme::kGreenBg : theme::kBg,
                                 g.defender_excluded ? theme::kGreen : theme::kMuted, 98, static_cast<int>(gi), true);
                    }
                    content_y += 96.0f;
                }
            }
        }
    }
    // ==================== 3. RESTORE & PRESETS ====================
    else if (selected_nav_ == kNavProfiles) {
        const auto& sys = sys_now;
        int rec_total = 0, rec_done = 0;
        for (const auto& tv : items) {
            if (tv.is_optional || logic::should_skip_tweak_for_hardware(tv.id, sys_now.on_battery, sys_now.low_ram, sys_now.has_ssd)) continue;
            ++rec_total;
            if (tv.state == TweakState::Applied || tv.state == TweakState::RebootNeeded) ++rec_done;
        }
        float ratio = logic::compute_progress_ratio(rec_done, rec_total);

        auto draw_section_card = [&](const wchar_t* title, const wchar_t* subtitle, D2D1_COLOR_F acc,
                                     const std::function<void(D2D1_RECT_F)>& body_fn, float h = 112.0f) {
            float y = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F cr{card_l, y, card_r, y + h};
            if (cr.bottom >= kTitleH && cr.top <= sz.height - bottom_bar_h) {
                fill_rrect(cr, 10.0f, theme::kCard);
                draw_rrect(cr, 10.0f, theme::kBorder);
                fill_rrect({cr.left + 1.5f, cr.top + 12.0f, cr.left + 4.5f, cr.bottom - 12.0f}, 1.5f, acc);
                draw_text(title, font_title_.ptr, {cr.left + 18, cr.top + 12, cr.right - 20, cr.top + 36}, theme::kText);
                draw_text(subtitle, font_small_mid_.ptr, {cr.left + 18, cr.top + 38, cr.right - 20, cr.top + 58}, theme::kMuted);
                body_fn(cr);
            }
            content_y += h + 12.0f;
        };

        draw_section_card(
            L"Restore & Rollback Protection",
            L"Every optimization is 100% reversible. Restore stock Windows settings or open Windows System Restore anytime.",
            theme::kGreen,
            [&](D2D1_RECT_F cr) {
                draw_btn({cr.left + 18, cr.bottom - 40, cr.left + 196, cr.bottom - 10}, L"Restore Stock Windows", theme::kRedBg, theme::kRed, 6, 0, true);
                draw_btn({cr.left + 206, cr.bottom - 40, cr.left + 388, cr.bottom - 10}, L"Create Restore Point", theme::kBtnPrimary, theme::kText, 4, 0, true);
                draw_btn({cr.left + 398, cr.bottom - 40, cr.left + 572, cr.bottom - 10}, L"Open System Restore", theme::kBg, theme::kSubtleText, 44, 0, true);
            }, 112.0f);

        std::wstring hw_line = sys.hardware_profile_tag() + L"  -  " + sys.one_line();
        draw_section_card(
            L"Optimization Presets & System Overview",
            hw_line.c_str(),
            theme::kText,
            [&](D2D1_RECT_F cr) {
                std::wstring plbl = L"Safe Gaming Progress: " + std::to_wstring(rec_done) + L" / " +
                                    std::to_wstring(rec_total) + L" (" + std::to_wstring(static_cast<int>(ratio * 100.0f)) + L"%)";
                draw_text(plbl, font_small_mid_.ptr, {cr.left + 18, cr.top + 62, cr.left + 300, cr.top + 84}, theme::kText);
                D2D1_RECT_F pbg{cr.left + 306, cr.top + 67, cr.right - 18, cr.top + 79};
                fill_rrect(pbg, 6.0f, theme::kBg);
                draw_rrect(pbg, 6.0f, theme::kBorder);
                target_safe_ratio_ = ratio;
                if (smooth_safe_ratio_ < 0.0f) smooth_safe_ratio_ = ratio;
                else if (std::fabs(smooth_safe_ratio_ - target_safe_ratio_) > 0.002f) request_anim_frame();
                float fw = (pbg.right - pbg.left) * std::clamp(smooth_safe_ratio_, 0.0f, 1.0f);
                bool safe_all_applied = (rec_total > 0 && rec_done == rec_total);
                if (fw > 2.0f) {
                    fill_rrect({pbg.left, pbg.top, pbg.left + fw, pbg.bottom}, 6.0f, theme::kGreen);
                }
                draw_btn({cr.left + 18, cr.bottom - 40, cr.left + 196, cr.bottom - 10}, L"Balanced Gaming (Safest)",
                         theme::kGreenBg, theme::kGreen, 67, 0, true);
                draw_btn({cr.left + 206, cr.bottom - 40, cr.left + 374, cr.bottom - 10}, L"Competitive Preset",
                         safe_all_applied ? theme::kGreenBg : theme::kBtnPrimary,
                         safe_all_applied ? theme::kGreen : theme::kText, 5, 0, true);
                draw_btn({cr.left + 384, cr.bottom - 40, cr.left + 530, cr.bottom - 10}, L"Audit Changed (" + std::to_wstring(applied_all) + L")", theme::kBg, theme::kText, 22, 1, true);
            }, 136.0f);

        size_t drift_cnt = top_drift;
        auto drift_list = engine_.drifted_names();
        std::wstring drift_sub;
        if (drift_cnt == 0) {
            drift_sub = L"All tweaks in your applied baseline are intact. No Windows Update resets detected.";
        } else {
            drift_sub = std::to_wstring(drift_cnt) + L" baseline tweak(s) reverted by Windows: ";
            for (size_t di = 0; di < drift_list.size() && di < 3; ++di) {
                if (di > 0) drift_sub += L", ";
                drift_sub += drift_list[di];
            }
            if (drift_list.size() > 3) drift_sub += L" ...";
        }
        draw_section_card(
            L"Custom Tweak Profiles (Export & Import .json)",
            L"Save your exact applied tweak selection to a JSON file for clean Windows installs or sharing with friends.",
            theme::kSubtleText,
            [&](D2D1_RECT_F cr) {
                draw_btn({cr.left + 18, cr.bottom - 40, cr.left + 216, cr.bottom - 10},
                         L"Export Profile (.json)", theme::kBtnPrimary, theme::kText, 90, 0, true);
                draw_btn({cr.left + 226, cr.bottom - 40, cr.left + 424, cr.bottom - 10},
                         L"Import Profile (.json)", theme::kBg, theme::kText, 91, 0, true);
            }, 112.0f);

        draw_section_card(
            L"Tweak Drift Detector & Quick Repair Shortcuts",
            drift_sub.c_str(),
            drift_cnt > 0 ? theme::kAmber : theme::kGreen,
            [&](D2D1_RECT_F cr) {
                draw_btn({cr.left + 18, cr.bottom - 40, cr.left + 196, cr.bottom - 10},
                         drift_cnt > 0 ? (L"Re-Apply Drifted (" + std::to_wstring(drift_cnt) + L")") : L"No Drift Detected",
                         drift_cnt > 0 ? theme::kAmberBg : theme::kGreenBg,
                         drift_cnt > 0 ? theme::kAmber : theme::kGreen, 46, 0, true);
                draw_btn({cr.left + 206, cr.bottom - 40, cr.left + 394, cr.bottom - 10}, L"Open 32-Fix Troubleshooter", theme::kBg, theme::kSubtleText, 68, 0, true);
                draw_btn({cr.left + 404, cr.bottom - 40, cr.left + 592, cr.bottom - 10}, L"Shader Cleaner & Monitor", theme::kBg, theme::kSubtleText, 69, 0, true);
            }, 112.0f);

        std::vector<const TweakView*> active_tweaks;
        for (const auto& tv : items) {
            if (tv.state == TweakState::Applied || tv.state == TweakState::RebootNeeded) {
                active_tweaks.push_back(&tv);
            }
        }
        if (!active_tweaks.empty()) {
            float hy = kTitleH + content_y - snapped_scroll_y;
            if (hy + 26.0f >= kTitleH && hy <= sz.height - bottom_bar_h) {
                draw_text(L"Applied Tweaks - Selective Undo (" + std::to_wstring(active_tweaks.size()) + L")",
                          font_title_.ptr, {card_l + 2, hy, card_r, hy + 24.0f}, theme::kText);
            }
            content_y += 30.0f;

            for (const TweakView* tv : active_tweaks) {
                float ry = kTitleH + content_y - snapped_scroll_y;
                D2D1_RECT_F ur{card_l, ry, card_r, ry + 44.0f};
                if (ur.bottom >= kTitleH && ur.top <= sz.height - bottom_bar_h) {
                    fill_rrect(ur, 8.0f, theme::kCard);
                    draw_rrect(ur, 8.0f, theme::kBorder);
                    draw_text(tv->name, font_body_mid_.ptr, {ur.left + 14, ur.top, ur.right - 110, ur.bottom}, theme::kText);
                    draw_btn({ur.right - 96, ur.top + 7, ur.right - 12, ur.bottom - 7},
                             L"Undo", theme::kBg, theme::kMuted, 3, static_cast<int>(tv->index), true);
                }
                content_y += 50.0f;
            }
        }
    }
    // ==================== 5. SETTINGS ====================
    else if (selected_nav_ == kNavSettings) {
        auto draw_set_card = [&](const wchar_t* title, const wchar_t* subtitle, D2D1_COLOR_F acc,
                                 const std::function<void(D2D1_RECT_F)>& body_fn, float h = 112.0f) {
            float y = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F cr{card_l, y, card_r, y + h};
            if (cr.bottom >= kTitleH && cr.top <= sz.height - bottom_bar_h) {
                fill_rrect(cr, 10.0f, theme::kCard);
                draw_rrect(cr, 10.0f, theme::kBorder);
                fill_rrect({cr.left + 1.5f, cr.top + 12.0f, cr.left + 4.5f, cr.bottom - 12.0f}, 1.5f, acc);
                draw_text(title, font_title_.ptr, {cr.left + 18, cr.top + 12, cr.right - 20, cr.top + 36}, theme::kText);
                draw_text(subtitle, font_small_mid_.ptr, {cr.left + 18, cr.top + 38, cr.right - 20, cr.top + 58}, theme::kMuted);
                body_fn(cr);
            }
            content_y += h + 12.0f;
        };

        draw_set_card(
            L"Interface Mode",
            L"Simple Mode keeps the clean 1-click beginner view. Advanced Mode unlocks all 70 modules, Startup, AppX, Tasks, and Monitor.",
            theme::kGreen,
            [&](D2D1_RECT_F cr) {
                draw_btn({cr.left + 18, cr.bottom - 40, cr.left + 168, cr.bottom - 10}, L"Simple Mode",
                         !advanced_mode_ ? theme::kGreenBg : theme::kBg,
                         !advanced_mode_ ? theme::kGreen : theme::kMuted, 66, 0, true);
                draw_btn({cr.left + 178, cr.bottom - 40, cr.left + 338, cr.bottom - 10}, L"Advanced Mode",
                         advanced_mode_ ? theme::kAmberBg : theme::kBg,
                         advanced_mode_ ? theme::kAmber : theme::kMuted, 66, 1, true);
            }, 112.0f);

        draw_set_card(
            L"Accent Color Presets",
            L"Customize the active accent color across buttons, toggle switches, and highlights.",
            theme::kGreen,
            [&](D2D1_RECT_F cr) {
                float ax = cr.left + 18.0f;
                for (int ai = 0; ai < 4; ++ai) {
                    bool sel = (accent_preset_ == ai);
                    draw_btn({ax, cr.bottom - 40, ax + 114, cr.bottom - 10},
                             theme::accent_preset_name(ai),
                             sel ? theme::kGreenBg : theme::kBg,
                             sel ? theme::kGreen : theme::kMuted, 55, ai, true);
                    ax += 122.0f;
                }
            }, 112.0f);

        draw_set_card(
            L"Appearance, Backdrop & Accessibility",
            L"Window size & position save automatically. Mica applies on Windows 11 22H2+ (solid Dark Slate on Windows 10).",
            theme::kSubtleText,
            [&](D2D1_RECT_F cr) {
                draw_btn({cr.left + 18, cr.bottom - 40, cr.left + 216, cr.bottom - 10},
                         mica_backdrop_ ? L"Win11 Mica Backdrop: ON" : L"Win11 Mica Backdrop: OFF",
                         mica_backdrop_ ? theme::kGreenBg : theme::kBg,
                         mica_backdrop_ ? theme::kGreen : theme::kMuted, 83, 0, true);
                draw_btn({cr.left + 224, cr.bottom - 40, cr.left + 420, cr.bottom - 10},
                         reduced_motion_ ? L"Reduced Motion: ON" : L"Reduced Motion: OFF",
                         reduced_motion_ ? theme::kGreenBg : theme::kBg,
                         reduced_motion_ ? theme::kGreen : theme::kMuted, 84, 0, true);
                draw_btn({cr.left + 428, cr.bottom - 40, cr.left + 626, cr.bottom - 10},
                         L"Command Palette (Ctrl+K)", theme::kBtnPrimary, theme::kText, 85, 0, true);
            }, 112.0f);

        draw_set_card(
            L"Scheduled Maintenance & Auto-Reapply (Zero Background Process)",
            L"Uses native Windows Task Scheduler (--reapply-drifted / --clean) so nothing stays resident in RAM.",
            theme::kSubtleText,
            [&](D2D1_RECT_F cr) {
                bool logon_on  = engine_.auto_reapply_logon_enabled();
                bool weekly_on = engine_.weekly_cleanup_enabled();
                draw_btn({cr.left + 18, cr.bottom - 40, cr.left + 210, cr.bottom - 10},
                         logon_on ? L"Auto-Reapply Logon: ON" : L"Auto-Reapply Logon: OFF",
                         logon_on ? theme::kGreenBg : theme::kBg,
                         logon_on ? theme::kGreen : theme::kMuted, 64, 0, true);
                draw_btn({cr.left + 218, cr.bottom - 40, cr.left + 422, cr.bottom - 10},
                         auto_reapply_on_launch_ ? L"Auto-Reapply Launch: ON" : L"Auto-Reapply Launch: OFF",
                         auto_reapply_on_launch_ ? theme::kGreenBg : theme::kBg,
                         auto_reapply_on_launch_ ? theme::kGreen : theme::kMuted, 65, 0, true);
                draw_btn({cr.left + 430, cr.bottom - 40, cr.left + 634, cr.bottom - 10},
                         weekly_on ? L"Weekly Cache Clean: ON" : L"Weekly Cache Clean: OFF",
                         weekly_on ? theme::kGreenBg : theme::kBg,
                         weekly_on ? theme::kGreen : theme::kMuted, 78, 0, true);
            }, 112.0f);

        draw_set_card(
            L"Updates, Session Log & About",
            L"Check GitHub for the latest release, view recent changes, or inspect the persistent session action log.",
            theme::kAmber,
            [&](D2D1_RECT_F cr) {
                std::wstring u_lbl = uinfo.available ? (L"Update " + uinfo.latest_version) : L"Check Updates";
                draw_btn({cr.left + 18, cr.bottom - 40, cr.left + 156, cr.bottom - 10}, u_lbl,
                         uinfo.available ? theme::kGreenBg : theme::kBtnPrimary,
                         uinfo.available ? theme::kGreen : theme::kText, 10, 0, true);
                draw_btn({cr.left + 164, cr.bottom - 40, cr.left + 292, cr.bottom - 10}, L"Session Log", theme::kBg, theme::kText, 35, 0, true);
                draw_btn({cr.left + 300, cr.bottom - 40, cr.left + 408, cr.bottom - 10}, L"What's New", theme::kBg, theme::kSubtleText, 36, 0, true);
                draw_btn({cr.left + 416, cr.bottom - 40, cr.left + 504, cr.bottom - 10}, L"About", theme::kBg, theme::kSubtleText, 11, 0, true);
                draw_btn({cr.left + 512, cr.bottom - 40, cr.left + 662, cr.bottom - 10}, L"Edit Custom AV List", theme::kBg, theme::kText, 92, 0, true);
            }, 112.0f);
    }

    float view_h = sz.height - kTitleH - bottom_bar_h;
    float layout_h = std::max(0.0f, content_y - view_slide_y) + 12.0f;
    max_scroll_ = std::max(0.0f, layout_h - view_h);
    if (scroll_y_ > max_scroll_) scroll_y_ = max_scroll_;
    if (target_scroll_y_ > max_scroll_) target_scroll_y_ = max_scroll_;

    main_sb_track_top_ = kTitleH + 8.0f;
    main_sb_track_h_ = std::max(0.0f, view_h - 16.0f);
    main_sb_thumb_h_ = 0.0f;
    main_sb_thumb_rc_ = {};
    if (max_scroll_ > 1.0f && view_h > 40.0f) {
        float thumb_h = std::max(36.0f, main_sb_track_h_ * (view_h / std::max(1.0f, layout_h)));
        float thumb_y = main_sb_track_top_ + (main_sb_track_h_ - thumb_h) * (scroll_y_ / max_scroll_);
        bool sb_hot = main_sb_dragging_ || (!modal_open && mouse_dip_.x >= sz.width - 18.0f && mouse_dip_.y >= kTitleH);
        float sb_w = sb_hot ? 7.0f : 4.5f;
        main_sb_thumb_h_ = thumb_h;
        main_sb_thumb_rc_ = {sz.width - sb_w - 4.0f, thumb_y, sz.width - 4.0f, thumb_y + thumb_h};
        if (main_sb_alpha_ > 0.01f) {
            D2D1_COLOR_F sb_col = sb_hot ? theme::kMuted : theme::kBorderStrong;
            sb_col.a = main_sb_alpha_ * (sb_hot ? 0.92f : 0.72f);
            fill_rrect(main_sb_thumb_rc_, sb_w * 0.5f, sb_col);
        }
    }

    rt_->PopAxisAlignedClip();

    // One-Click Reboot Prompt Banner
    if (reboot_banner_visible_.load()) {
        D2D1_RECT_F rb{kRailW + 1, sz.height - kFooterH - kRebootH, sz.width - 1, sz.height - kFooterH};
        brush_->SetColor(theme::kAmberBg);
        rt_->FillRectangle(rb, brush_.ptr);
        brush_->SetColor(theme::kAmber);
        rt_->DrawLine({rb.left, rb.top}, {rb.right, rb.top}, brush_.ptr, 1.0f);
        draw_text(L"Reboot required for kernel, MSI, GPU, or service changes to take full effect.",
                  font_small_mid_.ptr, {rb.left + 14, rb.top, rb.right - 180, rb.bottom}, theme::kAmber);
        draw_btn({rb.right - 166, rb.top + 4, rb.right - 44, rb.bottom - 4}, L"Restart PC Now", theme::kBg, theme::kAmber, 33, 0);
        draw_btn({rb.right - 36, rb.top + 4, rb.right - 10, rb.bottom - 4}, L"X", theme::kCard, theme::kMuted, 34, 0);
    }

    // Clean Minimalist Footer
    std::wstring foot;
    if (busy_.load()) {
        std::lock_guard lock(ui_mtx_);
        foot = busy_text_;
    } else if (!advanced_mode_ && selected_nav_ == kNavHome) {
        foot = L"All optimizations are 100% reversible. Press \"Restore\" at any time to undo.";
    } else {
        foot = engine_.last_log();
    }

    float prog = update_progress_.load();
    D2D1_RECT_F foot_rc{kRailW + 18.0f, sz.height - kFooterH, sz.width - 218.0f, sz.height};
    draw_text(foot, font_small_mid_.ptr, foot_rc, busy_.load() ? theme::kText : theme::kMuted);
    draw_text(std::wstring(L"v") + kAppVersion, font_small_mid_.ptr, {16.0f, sz.height - kFooterH, kRailW - 14.0f, sz.height}, theme::kMuted);
    draw_btn({sz.width - 208.0f, sz.height - kFooterH + 6.0f, sz.width - 110.0f, sz.height - 6.0f}, L"What's New", theme::kCard, theme::kSubtleText, 36, 0);
    draw_btn({sz.width - 102.0f, sz.height - kFooterH + 6.0f, sz.width - 14.0f, sz.height - 6.0f}, L"Session Log", theme::kCard, theme::kMuted, 35, 0);
    hits_.push_back({foot_rc, 35, 0});

    // Expanding tactile click pulses on recently clicked action buttons
    for (const auto& cp : click_pulses_) {
        auto ps = logic::compute_click_pulse(now_ms - cp.start_ms, 360.0);
        if (!ps.active) continue;
        D2D1_RECT_F pr{cp.rect.left - ps.expand_px, cp.rect.top - ps.expand_px,
                       cp.rect.right + ps.expand_px, cp.rect.bottom + ps.expand_px};
        D2D1_COLOR_F pcol{cp.color.r, cp.color.g, cp.color.b, ps.alpha};
        brush_->SetColor(pcol);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect({pr.left + 0.5f, pr.top + 0.5f, pr.right - 0.5f, pr.bottom - 0.5f}, 10.0f, 10.0f), brush_.ptr, 1.5f);
    }

    // Top-of-viewport laser scan bar + sharp tactical Busy HUD pill when running fixes/tweaks
    if (busy_.load() && prog < 0.0f) {
        float vw = sz.width - kRailW;
        float laser_w = vw * 0.24f;
        float lphase = static_cast<float>(std::fmod(now_ms, 1000.0)) / 1000.0f;
        float ll = kRailW + (vw + laser_w) * lphase - laser_w;
        float cl = std::max(kRailW, ll);
        float crx = std::min(sz.width, ll + laser_w);
        if (crx > cl) {
            brush_->SetColor(theme::kGreen);
            rt_->FillRectangle({cl, kTitleH - 1.5f, crx, kTitleH + 1.0f}, brush_.ptr);
        }

        float pw = std::min(460.0f, sz.width - kRailW - 48.0f);
        float px = kRailW + (sz.width - kRailW - pw) * 0.5f;
        float py = sz.height - bottom_bar_h - 62.0f;
        D2D1_RECT_F pill_rc{px, py, px + pw, py + 48.0f};
        fill_rrect({pill_rc.left + 2, pill_rc.top + 4, pill_rc.right + 2, pill_rc.bottom + 4}, 10.0f, D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.52f));
        fill_rrect(pill_rc, 10.0f, theme::kElevated);
        draw_rrect(pill_rc, 10.0f, theme::kBorderStrong);

        float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(std::fmod(now_ms, 850.0)) * 0.00739f);
        brush_->SetColor(D2D1::ColorF(theme::kGreen.r, theme::kGreen.g, theme::kGreen.b, 0.40f + 0.60f * pulse));
        rt_->FillRectangle({pill_rc.left + 15.0f, pill_rc.top + 14.0f, pill_rc.left + 23.0f, pill_rc.top + 22.0f}, brush_.ptr);
        draw_text(foot, font_body_mid_.ptr, {pill_rc.left + 32.0f, pill_rc.top + 6.0f, pill_rc.right - 14.0f, pill_rc.top + 30.0f}, theme::kText);

        D2D1_RECT_F trk{pill_rc.left + 14.0f, pill_rc.bottom - 10.0f, pill_rc.right - 14.0f, pill_rc.bottom - 5.0f};
        fill_rrect(trk, 2.5f, theme::kBg);
        float tw = trk.right - trk.left;
        float seg_w = tw * 0.30f;
        float phase = static_cast<float>(std::fmod(now_ms, 1100.0)) / 1100.0f;
        float seg_l = trk.left + (tw - seg_w) * (0.5f - 0.5f * std::cos(phase * 6.28318f));
        fill_rrect({seg_l, trk.top, seg_l + seg_w, trk.bottom}, 2.5f, theme::kGreen);
    }

    // Animated Sharp Tactical Toast Notification with animated vector checkmark
    if (!toast_text_.empty() && prog < 0.0f && !busy_.load()) {
        double elapsed_toast = (now_ms >= toast_start_ms_) ? (now_ms - toast_start_ms_) : 0.0;
        auto ts = logic::compute_toast_state(static_cast<unsigned long long>(elapsed_toast), 4500ULL);
        if (ts.visible) {
            float tw = std::min(468.0f, sz.width - kRailW - 44.0f);
            float th = 64.0f;
            float tx = sz.width - tw - 20.0f;
            float ty = sz.height - bottom_bar_h - th - 14.0f + ts.slide_offset;
            D2D1_RECT_F trc{tx, ty, tx + tw, ty + th};

            D2D1_COLOR_F acc = theme::kBorderStrong;
            D2D1_COLOR_F badge_fg = theme::kText;
            const wchar_t* tag = L"INFO";
            if (toast_kind_ == 1)      { acc = theme::kGreen; badge_fg = theme::kGreen; tag = L"DONE"; }
            else if (toast_kind_ == 2) { acc = theme::kAmber; badge_fg = theme::kAmber; tag = L"WARNING"; }
            else if (toast_kind_ == 3) { acc = theme::kRed;   badge_fg = theme::kRed;   tag = L"ERROR"; }

            fill_rrect({trc.left + 2, trc.top + 4, trc.right + 2, trc.bottom + 4}, 10.0f, D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.52f * ts.alpha));
            fill_rrect(trc, 10.0f, D2D1::ColorF(theme::kElevated.r, theme::kElevated.g, theme::kElevated.b, 0.98f * ts.alpha));
            D2D1_COLOR_F acc_a{acc.r, acc.g, acc.b, ts.alpha};
            draw_rrect(trc, 10.0f, D2D1::ColorF(acc.r, acc.g, acc.b, 0.72f * ts.alpha));
            fill_rrect({trc.left + 2.0f, trc.top + 10.0f, trc.left + 5.0f, trc.bottom - 10.0f}, 1.5f, acc_a);

            D2D1_RECT_F badge{trc.left + 12.0f, trc.top + 14.0f, trc.left + 84.0f, trc.top + 36.0f};
            fill_rrect(badge, 6.0f, D2D1::ColorF(acc.r, acc.g, acc.b, 0.14f * ts.alpha));
            draw_rrect(badge, 6.0f, acc_a);
            if (toast_kind_ == 1) {
                float chk_t = std::clamp(static_cast<float>(elapsed_toast / 320.0), 0.0f, 1.0f);
                draw_animated_checkmark({badge.left + 12.0f, (badge.top + badge.bottom) * 0.5f}, 9.5f, chk_t, acc_a, 1.8f);
                draw_text(tag, font_badge_.ptr, {badge.left + 16.0f, badge.top, badge.right - 2.0f, badge.bottom},
                          D2D1::ColorF(badge_fg.r, badge_fg.g, badge_fg.b, ts.alpha));
            } else {
                draw_text(tag, font_badge_.ptr, badge, D2D1::ColorF(badge_fg.r, badge_fg.g, badge_fg.b, ts.alpha));
            }

            draw_text(toast_text_, font_small_.ptr, {trc.left + 94.0f, trc.top + 10.0f, trc.right - 14.0f, trc.bottom - 12.0f},
                      D2D1::ColorF(theme::kText.r, theme::kText.g, theme::kText.b, ts.alpha));

            // Sharp glowing countdown bar along bottom edge
            float bw = (trc.right - trc.left - 8.0f) * ts.remaining_ratio;
            if (bw > 2.0f) {
                fill_rrect({trc.left + 4.0f, trc.bottom - 4.0f, trc.left + 4.0f + bw, trc.bottom - 1.5f},
                           0.0f, D2D1::ColorF(acc.r, acc.g, acc.b, 0.90f * ts.alpha));
            }
            hits_.push_back({trc, 45, 0});
        }
    }

    // Dedicated Animated Update Progress Bar Overlay (visible whenever downloading/installing update)
    if (prog >= 0.0f) {
        brush_->SetColor(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.65f));
        rt_->FillRectangle({0, 0, sz.width, sz.height}, brush_.ptr);

        float mw = std::min(520.0f, sz.width - 64.0f);
        float mh = 168.0f;
        D2D1_RECT_F m{sz.width * 0.5f - mw * 0.5f, sz.height * 0.5f - mh * 0.5f,
                      sz.width * 0.5f + mw * 0.5f, sz.height * 0.5f + mh * 0.5f};
        fill_rrect(m, 12.0f, theme::kCard);
        draw_rrect(m, 12.0f, theme::kBorderStrong);

        std::wstring utitle = L"Updating FuckWindowsBai" + (uinfo.latest_version.empty() ? L"" : (L" to " + uinfo.latest_version));
        draw_text(utitle, font_title_.ptr, {m.left + 22, m.top + 18, m.right - 22, m.top + 46}, theme::kText);
        draw_text(foot, font_body_.ptr, {m.left + 22, m.top + 52, m.right - 92, m.top + 78}, theme::kText);

        float clamped_p = std::clamp(prog, 0.0f, 1.0f);
        std::wstring pct_lbl = std::to_wstring(static_cast<int>(clamped_p * 100.0f)) + L"%";
        draw_text(pct_lbl, font_title_.ptr, {m.right - 88, m.top + 48, m.right - 22, m.top + 78}, theme::kText);

        D2D1_RECT_F bar_bg{m.left + 22, m.top + 92, m.right - 22, m.top + 114};
        fill_rrect(bar_bg, 8.0f, theme::kBg);
        draw_rrect(bar_bg, 8.0f, theme::kBorder);
        float fill_w = (bar_bg.right - bar_bg.left) * clamped_p;
        if (fill_w > 4.0f) {
            D2D1_RECT_F bar_fg{bar_bg.left, bar_bg.top, bar_bg.left + fill_w, bar_bg.bottom};
            fill_rrect(bar_fg, 8.0f, clamped_p >= 0.95f ? theme::kGreen : theme::kText);
            // Animated shimmer highlight moving across the filled progress bar
            float shim_w = std::min(64.0f, fill_w * 0.4f);
            float phase = static_cast<float>(std::fmod(now_ms, 1100.0)) / 1100.0f;
            float shim_l = bar_fg.left + (fill_w - shim_w) * phase;
            fill_rrect({shim_l, bar_fg.top + 2.0f, shim_l + shim_w, bar_fg.bottom - 2.0f},
                       6.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.28f));
        }

        draw_text(L"Please wait - FuckWindowsBai will replace itself and relaunch automatically.",
                  font_small_.ptr, {m.left + 22, m.top + 128, m.right - 22, m.bottom - 14}, theme::kMuted);
    }

    render_modals(sz, items);
    render_tooltip(sz, modal_open);

    brush_->SetColor(theme::kBorder);
    rt_->DrawRectangle({0.5f, 0.5f, sz.width - 0.5f, sz.height - 0.5f}, brush_.ptr, 1.0f);

    HRESULT end_hr = rt_->EndDraw();
    if (end_hr == D2DERR_RECREATE_TARGET) {
        discard_device_resources();
        return;
    }
    if (swap_chain_) {
        HRESULT pres_hr = swap_chain_->Present(1, 0);
        if (pres_hr == DXGI_ERROR_DEVICE_REMOVED || pres_hr == DXGI_ERROR_DEVICE_RESET) {
            discard_device_resources();
        }
    }
}

} // namespace maxopt
