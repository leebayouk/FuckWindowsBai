#include "ui/window.hpp"
#include "ui/window_internal.hpp"
#include "core/changelog.hpp"
#include "core/pure_logic.hpp"
#include "core/version.hpp"

#include <algorithm>
#include <cmath>

namespace maxopt {
using namespace ui_detail;

void MainWindow::render_modals(D2D1_SIZE_F sz, const std::vector<TweakView>& items) {
    // Modals (Info, Advanced Restore Point Confirm, Log Viewer, What's New, About) with smooth fade + scale-in
    modal_rect_ = {};
    const float ma = logic::ease_out_quint(std::clamp(modal_anim_, 0.01f, 1.0f));
    const float mscale = logic::lerp_float(0.965f, 1.0f, ma);
    const D2D1_POINT_2F mcenter{sz.width * 0.5f, sz.height * 0.5f};
    auto begin_modal_frame = [&](float backdrop_alpha) {
        brush_->SetColor(D2D1::ColorF(0.0f, 0.0f, 0.0f, backdrop_alpha * ma));
        rt_->FillRectangle({0, 0, sz.width, sz.height}, brush_.ptr);
        rt_->SetTransform(D2D1::Matrix3x2F::Scale(mscale, mscale, mcenter));
    };
    if (cmd_palette_open_) {
        begin_modal_frame(0.64f);
        const float mw = std::min(580.0f, sz.width - 48.0f);
        const size_t row_cnt = cmd_palette_results_.size();
        const float list_h = (row_cnt == 0) ? 48.0f : (static_cast<float>(row_cnt) * 46.0f + 8.0f);
        const float mh = 72.0f + list_h + 26.0f;
        const float top_y = std::max(54.0f, sz.height * 0.14f);
        D2D1_RECT_F m{sz.width * 0.5f - mw * 0.5f, top_y, sz.width * 0.5f + mw * 0.5f, top_y + mh};
        modal_rect_ = m;

        fill_rrect({m.left + 2.0f, m.top + 8.0f, m.right + 2.0f, m.bottom + 10.0f}, 14.0f, D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.48f * ma));
        fill_rrect(m, 12.0f, theme::kElevated);
        draw_rrect(m, 12.0f, theme::kBorderStrong);
        brush_->SetColor(theme::kHairline);
        rt_->DrawLine({m.left + 12.0f, m.top + 1.5f}, {m.right - 12.0f, m.top + 1.5f}, brush_.ptr, 1.0f);

        // Search input row
        D2D1_RECT_F ibox{m.left + 14.0f, m.top + 14.0f, m.right - 56.0f, m.top + 52.0f};
        fill_rrect(ibox, 8.0f, theme::kBg);
        draw_rrect(ibox, 8.0f, theme::kGreen);
        std::wstring qtxt = cmd_palette_query_.empty()
            ? L"Type a tweak, repair, game, or action..."
            : (cmd_palette_query_ + L"|");
        draw_text(qtxt, font_body_mid_.ptr, {ibox.left + 12.0f, ibox.top, ibox.right - 10.0f, ibox.bottom},
                  cmd_palette_query_.empty() ? theme::kMuted : theme::kText);

        D2D1_RECT_F close_r{m.right - 46.0f, m.top + 18.0f, m.right - 14.0f, m.top + 48.0f};
        fill_rrect(close_r, 6.0f, theme::kBg);
        draw_rrect(close_r, 6.0f, theme::kBorder);
        draw_text(L"Esc", font_badge_.ptr, close_r, theme::kMuted);
        hits_.push_back({close_r, 87, 0});

        brush_->SetColor(theme::kHairline);
        rt_->DrawLine({m.left + 12.0f, m.top + 62.0f}, {m.right - 12.0f, m.top + 62.0f}, brush_.ptr, 1.0f);

        float ry = m.top + 70.0f;
        if (cmd_palette_results_.empty()) {
            draw_text(L"No matching tweaks, fixes, games, or actions.", font_small_.ptr,
                      {m.left + 20.0f, ry + 10.0f, m.right - 20.0f, ry + 34.0f}, theme::kMuted);
        } else {
            int hovered_pal_idx = -1;
            for (size_t hi = 0; hi < cmd_palette_results_.size(); ++hi) {
                float h_ry = m.top + 70.0f + static_cast<float>(hi) * 46.0f;
                if (pt_in_rect(mouse_dip_, {m.left + 12.0f, h_ry, m.right - 12.0f, h_ry + 42.0f})) {
                    hovered_pal_idx = static_cast<int>(hi);
                    break;
                }
            }
            const int active_pal_idx = (hovered_pal_idx >= 0) ? hovered_pal_idx : cmd_palette_sel_;
            for (size_t i = 0; i < cmd_palette_results_.size(); ++i) {
                const auto& e = cmd_palette_results_[i];
                D2D1_RECT_F rr{m.left + 12.0f, ry, m.right - 12.0f, ry + 42.0f};
                bool sel = (static_cast<int>(i) == active_pal_idx);
                if (sel) {
                    fill_rrect(rr, 8.0f, theme::kElevatedHover);
                    draw_rrect(rr, 8.0f, theme::kHairline);
                }
                draw_text(e.title, font_body_mid_.ptr, {rr.left + 12.0f, rr.top + 3.0f, rr.right - 84.0f, rr.top + 22.0f}, theme::kText);
                draw_text(e.detail, font_small_mid_.ptr, {rr.left + 12.0f, rr.top + 22.0f, rr.right - 84.0f, rr.bottom - 3.0f}, theme::kMuted);

                D2D1_RECT_F brc{rr.right - 72.0f, rr.top + 10.0f, rr.right - 10.0f, rr.bottom - 10.0f};
                bool is_act = (e.badge == L"Active" || e.badge == L"Action");
                fill_rrect(brc, 6.0f, is_act ? theme::kGreenBg : theme::kBg);
                draw_rrect(brc, 6.0f, is_act ? theme::kGreen : theme::kBorder);
                draw_text(e.badge, font_badge_.ptr, brc, is_act ? theme::kGreen : theme::kSubtleText);
                hits_.push_back({rr, 86, static_cast<int>(i)});
                ry += 46.0f;
            }
        }
        draw_text(L"Up/Down to select   \u2022   Enter to run   \u2022   Esc to close", font_group_.ptr,
                  {m.left + 16.0f, m.bottom - 22.0f, m.right - 16.0f, m.bottom - 6.0f}, theme::kMuted);
    } else if (info_modal_idx_ >= 0 && static_cast<size_t>(info_modal_idx_) < items.size()) {
        const auto& tv = items[static_cast<size_t>(info_modal_idx_)];
        begin_modal_frame(0.72f);

        float mw = std::min(780.0f, sz.width - 48.0f);
        float mh = std::min(580.0f, sz.height - 48.0f);
        D2D1_RECT_F m{sz.width * 0.5f - mw * 0.5f, sz.height * 0.5f - mh * 0.5f,
                      sz.width * 0.5f + mw * 0.5f, sz.height * 0.5f + mh * 0.5f};
        modal_rect_ = m;
        fill_rrect(m, 12.0f, theme::kElevated);
        draw_rrect(m, 12.0f, tv.is_optional ? theme::kAmber : theme::kBorderStrong);

        draw_text(tv.name, font_title_.ptr, {m.left + 22, m.top + 12, m.right - 64, m.top + 44}, theme::kText);
        D2D1_RECT_F close_r{m.right - 46, m.top + 14, m.right - 16, m.top + 42};
        fill_rrect(close_r, 6.0f, theme::kBg);
        draw_rrect(close_r, 6.0f, theme::kBorder);
        draw_text(L"X", font_badge_.ptr, close_r, theme::kText);
        hits_.push_back({close_r, 12, 0});

        // Metadata badges row (Category, Reboot, Tier, Current State)
        float bx = m.left + 22.0f;
        float by = m.top + 48.0f;
        auto draw_pill = [&](const std::wstring& lbl, float pw, D2D1_COLOR_F bg, D2D1_COLOR_F fg) {
            D2D1_RECT_F pr{bx, by, bx + pw, by + 24.0f};
            fill_rrect(pr, 5.0f, bg);
            draw_rrect(pr, 5.0f, fg);
            draw_text(lbl, font_badge_.ptr, pr, fg);
            bx += pw + 8.0f;
        };
        draw_pill(category_label(tv.category), 152.0f, theme::kBg, theme::kSubtleText);
        draw_pill(tv.requires_reboot ? L"Reboot Required" : L"Instant Apply", 122.0f,
                  tv.requires_reboot ? theme::kAmberBg : theme::kBg,
                  tv.requires_reboot ? theme::kAmber : theme::kSubtleText);
        draw_pill(tv.is_optional ? L"Optional / Caution" : L"Recommended Safe", 142.0f,
                  tv.is_optional ? theme::kAmberBg : theme::kBg,
                  tv.is_optional ? theme::kAmber : theme::kSubtleText);

        const wchar_t* st_lbl = L"Status: Default";
        D2D1_COLOR_F st_col = theme::kMuted;
        switch (tv.state) {
            case TweakState::Applied:      st_lbl = L"Status: Applied";       st_col = theme::kGreen; break;
            case TweakState::Partial:      st_lbl = L"Status: Partial";       st_col = theme::kAmber; break;
            case TweakState::RebootNeeded: st_lbl = L"Status: Reboot Needed"; st_col = theme::kAmber; break;
            case TweakState::Error:        st_lbl = L"Status: Error";         st_col = theme::kRed;   break;
            default: break;
        }
        draw_pill(st_lbl, 146.0f, tv.state == TweakState::Applied ? theme::kGreenBg : theme::kBg, st_col);

        // Scrollable 4-section detail viewport with exact DirectWrite layout heights (zero clipping)
        D2D1_RECT_F sv{m.left + 18.0f, m.top + 82.0f, m.right - 18.0f, m.bottom - 58.0f};
        float sv_h = sv.bottom - sv.top;
        rt_->PushAxisAlignedClip(sv, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

        struct InfoSec {
            const wchar_t* heading;
            const std::wstring* body;
            D2D1_COLOR_F accent;
        };
        const InfoSec secs[4] = {
            {L"WHAT IT DOES", &tv.what_it_does, theme::kSubtleText},
            {L"WHEN ENABLED (APPLY)", &tv.on_enable_info, theme::kSubtleText},
            {L"WHEN DISABLED (REVERT)", &tv.on_disable_info, theme::kSubtleText},
            {L"SAFETY & REQUIREMENTS", &tv.safety_note, tv.is_optional ? theme::kAmber : theme::kSubtleText}
        };

        float sec_y = 4.0f;
        const float box_l = sv.left + 2.0f;
        const float box_r = sv.right - 12.0f;
        const float text_w = std::max(100.0f, (box_r - box_l) - 28.0f);

        for (const auto& s : secs) {
            ComPtr<IDWriteTextLayout> layout;
            float text_h = 36.0f;
            if (SUCCEEDED(dw_factory_->CreateTextLayout(
                    s.body->c_str(), static_cast<UINT32>(s.body->size()),
                    font_body_.ptr, text_w, 2000.0f, layout.put())) && layout) {
                DWRITE_TEXT_METRICS tm{};
                if (SUCCEEDED(layout->GetMetrics(&tm))) {
                    text_h = std::max(24.0f, tm.height + 4.0f);
                }
            }

            float card_h_s = 34.0f + text_h + 10.0f;
            float top_y = sv.top + sec_y - modal_scroll_y_;
            D2D1_RECT_F sr{box_l, top_y, box_r, top_y + card_h_s};
            if (sr.bottom >= sv.top && sr.top <= sv.bottom) {
                fill_rrect(sr, 8.0f, theme::kBg);
                draw_rrect(sr, 8.0f, theme::kBorder);
                fill_rrect({sr.left + 1.5f, sr.top + 8.0f, sr.left + 5.0f, sr.bottom - 8.0f}, 2.0f, s.accent);
                draw_text(s.heading, font_section_.ptr, {sr.left + 14.0f, sr.top + 8.0f, sr.right - 12.0f, sr.top + 28.0f}, s.accent);
                if (layout) {
                    brush_->SetColor(theme::kText);
                    rt_->DrawTextLayout({sr.left + 14.0f, sr.top + 32.0f}, layout.ptr, brush_.ptr);
                } else {
                    draw_text(*s.body, font_body_.ptr, {sr.left + 14.0f, sr.top + 32.0f, sr.right - 12.0f, sr.bottom - 6.0f}, theme::kText);
                }
            }
            sec_y += card_h_s + 10.0f;
        }

        modal_max_scroll_ = std::max(0.0f, sec_y + 4.0f - sv_h);
        if (modal_scroll_y_ > modal_max_scroll_) modal_scroll_y_ = modal_max_scroll_;
        if (modal_target_scroll_y_ > modal_max_scroll_) modal_target_scroll_y_ = modal_max_scroll_;

        modal_sb_track_top_ = sv.top + 4.0f;
        modal_sb_track_h_ = std::max(0.0f, sv_h - 8.0f);
        modal_sb_thumb_h_ = 0.0f;
        modal_sb_thumb_rc_ = {};
        if (modal_max_scroll_ > 1.0f && sv_h > 40.0f) {
            float thumb_h = std::max(30.0f, modal_sb_track_h_ * (sv_h / (sec_y + 4.0f)));
            float thumb_y = modal_sb_track_top_ + (modal_sb_track_h_ - thumb_h) * (modal_scroll_y_ / modal_max_scroll_);
            bool sb_hot = modal_sb_dragging_ || (mouse_dip_.x >= sv.right - 16.0f && mouse_dip_.x <= sv.right + 4.0f &&
                                                 mouse_dip_.y >= modal_sb_track_top_ && mouse_dip_.y <= modal_sb_track_top_ + modal_sb_track_h_);
            float sb_w = sb_hot ? 6.5f : 4.5f;
            modal_sb_thumb_h_ = thumb_h;
            modal_sb_thumb_rc_ = {sv.right - sb_w - 2.0f, thumb_y, sv.right - 2.0f, thumb_y + thumb_h};
            if (modal_sb_alpha_ > 0.01f) {
                D2D1_COLOR_F sb_col = sb_hot ? theme::kMuted : theme::kBorderStrong;
                sb_col.a = modal_sb_alpha_ * (sb_hot ? 0.92f : 0.72f);
                fill_rrect(modal_sb_thumb_rc_, sb_w * 0.5f, sb_col);
            }
        }

        rt_->PopAxisAlignedClip();

        // Modal footer bar: Live detail + quick Apply / Revert / Close buttons
        brush_->SetColor(theme::kBorder);
        rt_->DrawLine({m.left + 18, m.bottom - 52}, {m.right - 18, m.bottom - 52}, brush_.ptr, 1.0f);
        draw_text(L"Live: " + tv.detail, font_small_mid_.ptr, {m.left + 22, m.bottom - 44, m.right - 310, m.bottom - 12}, theme::kMuted);

        auto draw_mbtn = [&](D2D1_RECT_F r, const wchar_t* lbl, D2D1_COLOR_F bg, D2D1_COLOR_F fg, int kind) {
            bool hot = pt_in_rect(mouse_dip_, r);
            uint64_t hkey = make_hit_key(kind, 0);
            if (hot) hovered_hit_key_ = hkey;
            bool pressed = (hot && pressed_hit_key_ == hkey);
            float ht = 0.0f;
            if (auto it = hover_alphas_.find(hkey); it != hover_alphas_.end()) ht = it->second;
            else if (hot) ht = 0.25f;
            D2D1_RECT_F dr = pressed ? D2D1::RectF(r.left, r.top + 1.0f, r.right, r.bottom + 1.0f) : r;
            fill_rrect(dr, 7.0f, pressed ? theme::kBtnPressed : lerp_color(bg, theme::kCardHover, ht));
            draw_rrect(dr, 7.0f, lerp_color(theme::kBorder, theme::kBorderStrong, ht));
            draw_text(lbl, font_badge_.ptr, dr, fg);
            hits_.push_back({r, kind, 0});
        };
        draw_mbtn({m.right - 300, m.bottom - 44, m.right - 204, m.bottom - 12}, L"Apply Now", theme::kBtnPrimary, theme::kText, 37);
        draw_mbtn({m.right - 196, m.bottom - 44, m.right - 112, m.bottom - 12}, L"Revert", theme::kBg, theme::kMuted, 38);
        draw_mbtn({m.right - 104, m.bottom - 44, m.right - 20, m.bottom - 12}, L"Close", theme::kCard, theme::kText, 12);
    } else if (confirm_modal_idx_ >= 0 && static_cast<size_t>(confirm_modal_idx_) < items.size()) {
        const auto& tv = items[static_cast<size_t>(confirm_modal_idx_)];
        begin_modal_frame(0.68f);

        D2D1_RECT_F m{sz.width * 0.5f - 310, sz.height * 0.5f - 155, sz.width * 0.5f + 310, sz.height * 0.5f + 155};
        modal_rect_ = m;
        fill_rrect(m, 12.0f, theme::kElevated);
        draw_rrect(m, 12.0f, theme::kAmber);

        draw_text(L"Advanced Feature - Create Restore Point?", font_title_.ptr, {m.left + 22, m.top + 14, m.right - 64, m.top + 46}, theme::kAmber);
        D2D1_RECT_F close_r{m.right - 46, m.top + 14, m.right - 16, m.top + 42};
        fill_rrect(close_r, 6.0f, theme::kBg);
        draw_rrect(close_r, 6.0f, theme::kBorder);
        draw_text(L"X", font_badge_.ptr, close_r, theme::kText);
        hits_.push_back({close_r, 12, 0});

        draw_text(tv.name, font_title_.ptr, {m.left + 22, m.top + 52, m.right - 22, m.top + 80}, theme::kText);
        auto ac = engine_.system_summary().anti_cheat;
        std::wstring ac_warn = logic::anti_cheat_conflict_warning(tv.id, ac.has_vanguard, ac.has_faceit, ac.has_eac);
        if (!ac_warn.empty()) {
            D2D1_RECT_F ac_rc{m.left + 22, m.top + 84, m.right - 22, m.top + 124};
            fill_rrect(ac_rc, 8.0f, theme::kRedBg);
            draw_rrect(ac_rc, 8.0f, theme::kRed);
            draw_text(ac_warn, font_small_.ptr, {ac_rc.left + 10, ac_rc.top + 5, ac_rc.right - 10, ac_rc.bottom - 4}, theme::kRed);
            draw_text(tv.safety_note, font_small_.ptr, {m.left + 22, m.top + 132, m.right - 22, m.bottom - 64}, theme::kMuted);
        } else {
            draw_text(tv.safety_note, font_body_.ptr, {m.left + 22, m.top + 86, m.right - 22, m.bottom - 68}, theme::kMuted);
        }

        auto draw_mbtn = [&](D2D1_RECT_F r, const wchar_t* lbl, D2D1_COLOR_F bg, D2D1_COLOR_F fg, int kind) {
            bool hot = pt_in_rect(mouse_dip_, r);
            uint64_t hkey = make_hit_key(kind, 0);
            if (hot) hovered_hit_key_ = hkey;
            bool pressed = (hot && pressed_hit_key_ == hkey);
            float ht = 0.0f;
            if (auto it = hover_alphas_.find(hkey); it != hover_alphas_.end()) ht = it->second;
            else if (hot) ht = 0.25f;
            D2D1_RECT_F dr = pressed ? D2D1::RectF(r.left, r.top + 1.0f, r.right, r.bottom + 1.0f) : r;
            fill_rrect(dr, 7.0f, pressed ? theme::kBtnPressed : lerp_color(bg, theme::kCardHover, ht));
            draw_rrect(dr, 7.0f, lerp_color(theme::kBorder, theme::kBorderStrong, ht));
            draw_text(lbl, font_badge_.ptr, dr, fg);
            hits_.push_back({r, kind, 0});
        };
        draw_mbtn({m.left + 22, m.bottom - 52, m.left + 258, m.bottom - 18}, L"Create Restore Point & Apply", theme::kBtnPrimary, theme::kText, 13);
        draw_mbtn({m.left + 268, m.bottom - 52, m.left + 448, m.bottom - 18}, L"Apply Without Restore Pt", theme::kBtnPrimary, theme::kText, 14);
        draw_mbtn({m.right - 120, m.bottom - 52, m.right - 22, m.bottom - 18}, L"Cancel", theme::kBg, theme::kMuted, 12);
    } else if (prot_confirm_kind_ != 0) {
        begin_modal_frame(0.70f);
        D2D1_RECT_F m{sz.width * 0.5f - 300, sz.height * 0.5f - 140, sz.width * 0.5f + 300, sz.height * 0.5f + 140};
        modal_rect_ = m;
        fill_rrect(m, 12.0f, theme::kElevated);
        draw_rrect(m, 12.0f, theme::kRed);

        const bool is_appx = (prot_confirm_kind_ == 2);
        draw_text(is_appx ? L"Protected System / Store Package" : L"Protected System / Anti-Cheat Item",
                  font_title_.ptr, {m.left + 22, m.top + 14, m.right - 64, m.top + 44}, theme::kRed);
        D2D1_RECT_F close_r{m.right - 46, m.top + 14, m.right - 16, m.top + 42};
        fill_rrect(close_r, 6.0f, theme::kBg);
        draw_rrect(close_r, 6.0f, theme::kBorder);
        draw_text(L"X", font_badge_.ptr, close_r, theme::kText);
        hits_.push_back({close_r, 12, 0});

        draw_text(prot_confirm_name_, font_title_.ptr, {m.left + 22, m.top + 48, m.right - 22, m.top + 72}, theme::kText);
        draw_text(prot_confirm_detail_, font_small_mid_.ptr, {m.left + 22, m.top + 72, m.right - 22, m.top + 92}, theme::kSubtleText);
        std::wstring warn_body = is_appx
            ? L"This package is tagged Protected (Store, WebView2, VCLibs, or Shell component). Removing it can break Microsoft Store, Snipping Tool, or UWP apps. Only the current-user package will be removed so OS recovery stays intact."
            : L"This item is tagged System / AC (anti-cheat, security, driver, or core Windows service). Disabling it may break VALORANT Vanguard, Windows Security, or audio until re-enabled.";
        draw_text(warn_body, font_body_.ptr, {m.left + 22, m.top + 98, m.right - 22, m.bottom - 62}, theme::kMuted);

        auto draw_pbtn = [&](D2D1_RECT_F r, const wchar_t* lbl, D2D1_COLOR_F bg, D2D1_COLOR_F fg, int kind) {
            bool hot = pt_in_rect(mouse_dip_, r);
            uint64_t hkey = make_hit_key(kind, 0);
            if (hot) hovered_hit_key_ = hkey;
            bool pressed = (hot && pressed_hit_key_ == hkey);
            float ht = 0.0f;
            if (auto it = hover_alphas_.find(hkey); it != hover_alphas_.end()) ht = it->second;
            else if (hot) ht = 0.25f;
            D2D1_RECT_F dr = pressed ? D2D1::RectF(r.left, r.top + 1.0f, r.right, r.bottom + 1.0f) : r;
            fill_rrect(dr, 7.0f, pressed ? theme::kBtnPressed : lerp_color(bg, theme::kCardHover, ht));
            draw_rrect(dr, 7.0f, lerp_color(theme::kBorder, theme::kBorderStrong, ht));
            draw_text(lbl, font_badge_.ptr, dr, fg);
            hits_.push_back({r, kind, 0});
        };
        draw_pbtn({m.left + 22, m.bottom - 50, m.left + 226, m.bottom - 16},
                  is_appx ? L"Uninstall Anyway" : L"Disable Anyway", theme::kRedBg, theme::kRed, 99);
        draw_pbtn({m.right - 122, m.bottom - 50, m.right - 22, m.bottom - 16}, L"Cancel", theme::kBg, theme::kText, 12);
    } else if (log_modal_open_) {
        begin_modal_frame(0.68f);

        float mw = std::min(780.0f, sz.width - 48.0f);
        float mh = std::min(520.0f, sz.height - 48.0f);
        D2D1_RECT_F m{sz.width * 0.5f - mw * 0.5f, sz.height * 0.5f - mh * 0.5f,
                      sz.width * 0.5f + mw * 0.5f, sz.height * 0.5f + mh * 0.5f};
        modal_rect_ = m;
        fill_rrect(m, 12.0f, theme::kElevated);
        draw_rrect(m, 12.0f, theme::kBorderStrong);

        draw_text(L"Persistent Session Action Log", font_title_.ptr, {m.left + 20, m.top + 12, m.right - 64, m.top + 42}, theme::kText);
        draw_text(engine_.log_file_path(), font_small_mid_.ptr, {m.left + 20, m.top + 42, m.right - 20, m.top + 60}, theme::kSubtleText);

        D2D1_RECT_F close_r{m.right - 46, m.top + 14, m.right - 16, m.top + 42};
        fill_rrect(close_r, 6.0f, theme::kBg);
        draw_rrect(close_r, 6.0f, theme::kBorder);
        draw_text(L"X", font_badge_.ptr, close_r, theme::kText);
        hits_.push_back({close_r, 12, 0});

        D2D1_RECT_F sv{m.left + 18.0f, m.top + 66.0f, m.right - 18.0f, m.bottom - 56.0f};
        float sv_h = std::max(40.0f, sv.bottom - sv.top);
        fill_rrect(sv, 8.0f, theme::kBg);
        draw_rrect(sv, 8.0f, theme::kBorder);
        rt_->PushAxisAlignedClip(sv, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

        auto lines = engine_.log_lines();
        std::wstring joined;
        size_t start = (lines.size() > 200) ? (lines.size() - 200) : 0;
        for (size_t i = start; i < lines.size(); ++i) {
            if (!joined.empty()) joined += L"\n";
            joined += lines[i];
        }
        if (joined.empty()) joined = L"No actions logged yet in this session.";

        const float text_w = std::max(120.0f, (sv.right - sv.left) - 28.0f);
        ComPtr<IDWriteTextLayout> log_layout;
        float content_h = 40.0f;
        if (SUCCEEDED(dw_factory_->CreateTextLayout(
                joined.c_str(), static_cast<UINT32>(joined.size()),
                font_small_.ptr, text_w, 12000.0f, log_layout.put())) && log_layout) {
            DWRITE_TEXT_METRICS tm{};
            if (SUCCEEDED(log_layout->GetMetrics(&tm))) {
                content_h = std::max(28.0f, tm.height + 20.0f);
            }
            brush_->SetColor(theme::kSubtleText);
            rt_->DrawTextLayout({sv.left + 12.0f, sv.top + 10.0f - modal_scroll_y_}, log_layout.ptr, brush_.ptr);
        } else {
            draw_text(joined, font_small_.ptr, {sv.left + 12.0f, sv.top + 10.0f, sv.right - 14.0f, sv.bottom - 8.0f}, theme::kMuted);
        }

        modal_max_scroll_ = std::max(0.0f, content_h - sv_h);
        if (modal_scroll_y_ > modal_max_scroll_) modal_scroll_y_ = modal_max_scroll_;
        if (modal_target_scroll_y_ > modal_max_scroll_) modal_target_scroll_y_ = modal_max_scroll_;

        modal_sb_track_top_ = sv.top + 4.0f;
        modal_sb_track_h_ = std::max(0.0f, sv_h - 8.0f);
        modal_sb_thumb_h_ = 0.0f;
        modal_sb_thumb_rc_ = {};
        if (modal_max_scroll_ > 1.0f && sv_h > 40.0f) {
            float thumb_h = std::max(30.0f, modal_sb_track_h_ * (sv_h / content_h));
            float thumb_y = modal_sb_track_top_ + (modal_sb_track_h_ - thumb_h) * (modal_scroll_y_ / modal_max_scroll_);
            bool sb_hot = modal_sb_dragging_ || (mouse_dip_.x >= sv.right - 16.0f && mouse_dip_.x <= sv.right + 4.0f &&
                                                 mouse_dip_.y >= modal_sb_track_top_ && mouse_dip_.y <= modal_sb_track_top_ + modal_sb_track_h_);
            float sb_w = sb_hot ? 6.5f : 4.5f;
            modal_sb_thumb_h_ = thumb_h;
            modal_sb_thumb_rc_ = {sv.right - sb_w - 2.0f, thumb_y, sv.right - 2.0f, thumb_y + thumb_h};
            if (modal_sb_alpha_ > 0.01f) {
                D2D1_COLOR_F sb_col = sb_hot ? theme::kMuted : theme::kBorderStrong;
                sb_col.a = modal_sb_alpha_ * (sb_hot ? 0.92f : 0.72f);
                fill_rrect(modal_sb_thumb_rc_, sb_w * 0.5f, sb_col);
            }
        }
        rt_->PopAxisAlignedClip();

        auto draw_lbtn = [&](D2D1_RECT_F r, const wchar_t* lbl, D2D1_COLOR_F bg, D2D1_COLOR_F fg, int kind) {
            bool hot = pt_in_rect(mouse_dip_, r);
            uint64_t hkey = make_hit_key(kind, 0);
            if (hot) hovered_hit_key_ = hkey;
            bool pressed = (hot && pressed_hit_key_ == hkey);
            float ht = 0.0f;
            if (auto it = hover_alphas_.find(hkey); it != hover_alphas_.end()) ht = it->second;
            else if (hot) ht = 0.25f;
            D2D1_RECT_F dr = pressed ? D2D1::RectF(r.left, r.top + 1.0f, r.right, r.bottom + 1.0f) : r;
            fill_rrect(dr, 7.0f, pressed ? theme::kBtnPressed : lerp_color(bg, theme::kCardHover, ht));
            draw_rrect(dr, 7.0f, lerp_color(theme::kBorder, theme::kBorderStrong, ht));
            draw_text(lbl, font_badge_.ptr, dr, fg);
            hits_.push_back({r, kind, 0});
        };
        draw_text(std::to_wstring(lines.size()) + L" log entry(s)", font_small_mid_.ptr,
                  {m.left + 20, m.bottom - 44, m.left + 220, m.bottom - 12}, theme::kMuted);
        draw_lbtn({m.right - 344, m.bottom - 44, m.right - 242, m.bottom - 12}, L"Copy Log", theme::kBtnPrimary, theme::kText, 93);
        draw_lbtn({m.right - 234, m.bottom - 44, m.right - 114, m.bottom - 12}, L"Open Log File", theme::kBg, theme::kSubtleText, 94);
        draw_lbtn({m.right - 106, m.bottom - 44, m.right - 18, m.bottom - 12}, L"Close", theme::kCard, theme::kText, 12);
    } else if (whats_new_modal_open_) {
        begin_modal_frame(0.70f);

        float mw = std::min(780.0f, sz.width - 48.0f);
        float mh = std::min(580.0f, sz.height - 36.0f);
        D2D1_RECT_F m{sz.width * 0.5f - mw * 0.5f, sz.height * 0.5f - mh * 0.5f,
                      sz.width * 0.5f + mw * 0.5f, sz.height * 0.5f + mh * 0.5f};
        modal_rect_ = m;
        fill_rrect(m, 12.0f, theme::kElevated);
        draw_rrect(m, 12.0f, theme::kBorderStrong);

        draw_text(L"What's New in FuckWindowsBai", font_title_.ptr, {m.left + 22, m.top + 14, m.right - 64, m.top + 42}, theme::kText);
        draw_text(L"Showing the 3 most recent releases (scroll to view full notes)", font_small_mid_.ptr, {m.left + 22, m.top + 42, m.right - 64, m.top + 60}, theme::kMuted);

        D2D1_RECT_F close_r{m.right - 46, m.top + 14, m.right - 16, m.top + 42};
        fill_rrect(close_r, 6.0f, theme::kBg);
        draw_rrect(close_r, 6.0f, theme::kBorder);
        draw_text(L"X", font_badge_.ptr, close_r, theme::kText);
        hits_.push_back({close_r, 12, 0});

        D2D1_RECT_F sv{m.left + 18.0f, m.top + 64.0f, m.right - 18.0f, m.bottom - 52.0f};
        float sv_h = std::max(40.0f, sv.bottom - sv.top);
        rt_->PushAxisAlignedClip(sv, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

        auto notes = logic::recent_changelog(3);
        float sec_y = 2.0f;
        const float box_l = sv.left + 2.0f;
        const float box_r = sv.right - 12.0f;
        const float text_w = std::max(120.0f, (box_r - box_l) - 30.0f);
        for (size_t i = 0; i < notes.size(); ++i) {
            const auto& n = notes[i];
            std::wstring bullets;
            for (size_t bi = 0; bi < n.highlights.size(); ++bi) {
                if (bi > 0) bullets += L"\n";
                bullets += L"- ";
                bullets += n.highlights[bi];
            }
            ComPtr<IDWriteTextLayout> layout;
            float body_h = 92.0f;
            if (SUCCEEDED(dw_factory_->CreateTextLayout(
                    bullets.c_str(), static_cast<UINT32>(bullets.size()),
                    font_small_.ptr, text_w, 800.0f, layout.put())) && layout) {
                DWRITE_TEXT_METRICS tm{};
                if (SUCCEEDED(layout->GetMetrics(&tm))) {
                    body_h = std::max(54.0f, tm.height + 6.0f);
                }
            }
            const float ch = 46.0f + body_h;
            float cy = sv.top + sec_y - modal_scroll_y_;
            D2D1_RECT_F cr{box_l, cy, box_r, cy + ch};
            if (cr.bottom >= sv.top && cr.top <= sv.bottom) {
                D2D1_COLOR_F acc = (i == 0) ? theme::kGreen : (i == 1 ? theme::kSubtleText : theme::kMuted);
                fill_rrect(cr, 8.0f, theme::kBg);
                draw_rrect(cr, 8.0f, i == 0 ? theme::kGreen : theme::kBorder);
                fill_rrect({cr.left + 1.5f, cr.top + 8, cr.left + 5.0f, cr.bottom - 8}, 2.0f, acc);

                D2D1_RECT_F vp{cr.left + 14, cr.top + 10, cr.left + 76, cr.top + 32};
                fill_rrect(vp, 5.0f, i == 0 ? theme::kGreenBg : theme::kCard);
                draw_rrect(vp, 5.0f, acc);
                draw_text(std::wstring(n.version), font_badge_.ptr, vp, acc);

                float head_x = cr.left + 84;
                if (i == 0) {
                    D2D1_RECT_F lp{cr.left + 82, cr.top + 10, cr.left + 140, cr.top + 32};
                    fill_rrect(lp, 5.0f, theme::kGreenBg);
                    draw_rrect(lp, 5.0f, theme::kGreen);
                    draw_text(L"LATEST", font_badge_.ptr, lp, theme::kGreen);
                    head_x = cr.left + 148;
                }
                draw_text(std::wstring(n.headline), font_title_.ptr, {head_x, cr.top + 8, cr.right - 12, cr.top + 34}, theme::kText);

                if (layout) {
                    brush_->SetColor(theme::kMuted);
                    rt_->DrawTextLayout({cr.left + 16.0f, cr.top + 38.0f}, layout.ptr, brush_.ptr);
                } else {
                    draw_text(bullets, font_small_.ptr, {cr.left + 16, cr.top + 38, cr.right - 14, cr.bottom - 6}, theme::kMuted);
                }
            }
            sec_y += ch + 10.0f;
        }

        modal_max_scroll_ = std::max(0.0f, sec_y + 4.0f - sv_h);
        if (modal_scroll_y_ > modal_max_scroll_) modal_scroll_y_ = modal_max_scroll_;
        if (modal_target_scroll_y_ > modal_max_scroll_) modal_target_scroll_y_ = modal_max_scroll_;

        modal_sb_track_top_ = sv.top + 4.0f;
        modal_sb_track_h_ = std::max(0.0f, sv_h - 8.0f);
        modal_sb_thumb_h_ = 0.0f;
        modal_sb_thumb_rc_ = {};
        if (modal_max_scroll_ > 1.0f && sv_h > 40.0f) {
            float thumb_h = std::max(30.0f, modal_sb_track_h_ * (sv_h / (sec_y + 4.0f)));
            float thumb_y = modal_sb_track_top_ + (modal_sb_track_h_ - thumb_h) * (modal_scroll_y_ / modal_max_scroll_);
            bool sb_hot = modal_sb_dragging_ || (mouse_dip_.x >= sv.right - 16.0f && mouse_dip_.x <= sv.right + 4.0f &&
                                                 mouse_dip_.y >= modal_sb_track_top_ && mouse_dip_.y <= modal_sb_track_top_ + modal_sb_track_h_);
            float sb_w = sb_hot ? 6.5f : 4.5f;
            modal_sb_thumb_h_ = thumb_h;
            modal_sb_thumb_rc_ = {sv.right - sb_w - 2.0f, thumb_y, sv.right - 2.0f, thumb_y + thumb_h};
            if (modal_sb_alpha_ > 0.01f) {
                D2D1_COLOR_F sb_col = sb_hot ? theme::kMuted : theme::kBorderStrong;
                sb_col.a = modal_sb_alpha_ * (sb_hot ? 0.92f : 0.72f);
                fill_rrect(modal_sb_thumb_rc_, sb_w * 0.5f, sb_col);
            }
        }
        rt_->PopAxisAlignedClip();

        D2D1_RECT_F ok_r{m.right - 116, m.bottom - 42, m.right - 20, m.bottom - 12};
        bool ok_hot = pt_in_rect(mouse_dip_, ok_r);
        fill_rrect(ok_r, 6.0f, ok_hot ? theme::kCardHover : theme::kBtnPrimary);
        draw_rrect(ok_r, 6.0f, ok_hot ? theme::kBorderStrong : theme::kBorder);
        draw_text(L"Got it", font_badge_.ptr, ok_r, theme::kText);
        hits_.push_back({ok_r, 12, 0});
    } else if (about_modal_open_) {
        begin_modal_frame(0.65f);

        D2D1_RECT_F m{sz.width * 0.5f - 315, sz.height * 0.5f - 190, sz.width * 0.5f + 315, sz.height * 0.5f + 190};
        modal_rect_ = m;
        fill_rrect(m, 12.0f, theme::kElevated);
        draw_rrect(m, 12.0f, theme::kBorderStrong);

        draw_app_logo({m.left + 20, m.top + 16, m.left + 116, m.top + 112});
        draw_text(std::wstring(L"FuckWindowsBai v") + kAppVersion, font_title_.ptr, {m.left + 130, m.top + 34, m.right - 60, m.top + 66}, theme::kText);
        draw_text(L"Windows Gaming Optimizer, Game Booster & 32-Fix Troubleshooter", font_small_mid_.ptr, {m.left + 130, m.top + 66, m.right - 60, m.top + 92}, theme::kGreen);

        D2D1_RECT_F close_r{m.right - 46, m.top + 18, m.right - 16, m.top + 46};
        fill_rrect(close_r, 6.0f, theme::kBg);
        draw_rrect(close_r, 6.0f, theme::kBorder);
        draw_text(L"X", font_badge_.ptr, close_r, theme::kText);
        hits_.push_back({close_r, 12, 0});

        auto sys = engine_.system_summary();
        std::wstring about_txt =
            L"Built in native C++20 (Win32 + D3D11 DXGI Flip-Model Direct2D) by leebayouk.\n"
            L"Zero background residency: 70 optimization modules, EcoQoS Game Booster, Per-Game Optimizer, 32 repairs & SHA-256 verified updates.\n\n"
            L"Vanguard & EAC Safe Defaults: Apply Safe Preset protects TPM, Secure Boot, HVCI/VBS, "
            L"vgc/vgk, EventLog, BFE, Defender, Windows Update, and Microsoft Store.\n\n"
            L"Hardware: " + sys.hardware_profile_tag() + L" - " + sys.one_line() + L"\n"
            L"Data: %ProgramData%\\FuckWindowsBai\\ (snapshots, logs, baseline)";
        draw_text(about_txt, font_body_.ptr, {m.left + 22, m.top + 126, m.right - 22, m.bottom - 18}, theme::kMuted);
    }

    rt_->SetTransform(D2D1::Matrix3x2F::Identity());

}

void MainWindow::render_tooltip(D2D1_SIZE_F sz, bool modal_open) {
    // Floating hover tooltip with 380ms dwell delay & smooth fade-in
    if (modal_open || pressed_hit_key_ != 0 || mouse_dip_.x < 0.0f || mouse_dip_.y < 0.0f) {
        tooltip_hit_key_ = 0;
        return;
    }

    std::wstring_view tip;
    uint64_t tkey = 0;
    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
        if (!pt_in_rect(mouse_dip_, it->rect)) continue;
        tip = logic::tooltip_for_hit(it->kind, it->param, selected_nav_);
        if (!tip.empty()) {
            tkey = make_hit_key(it->kind, it->param);
            break;
        }
    }
    if (tip.empty()) {
        tooltip_hit_key_ = 0;
        return;
    }

    const double now_ms = qpc_now_ms();
    if (tkey != tooltip_hit_key_) {
        tooltip_hit_key_ = tkey;
        tooltip_hover_start_ms_ = now_ms;
        request_anim_frame();
        return;
    }

    const float alpha = reduced_motion_
        ? ((now_ms - tooltip_hover_start_ms_) >= 380.0 ? 1.0f : 0.0f)
        : logic::compute_tooltip_alpha(now_ms - tooltip_hover_start_ms_, 380.0, 120.0);
    if (alpha < 0.01f) {
        request_anim_frame();
        return;
    }

    constexpr float kMaxTipW = 310.0f;
    float text_w = kMaxTipW;
    float text_h = 20.0f;
    ComPtr<IDWriteTextLayout> tip_layout;
    if (SUCCEEDED(dw_factory_->CreateTextLayout(
            tip.data(), static_cast<UINT32>(tip.size()),
            font_small_.ptr, kMaxTipW, 200.0f, tip_layout.put())) && tip_layout) {
        DWRITE_TEXT_METRICS tm{};
        if (SUCCEEDED(tip_layout->GetMetrics(&tm))) {
            text_w = std::min(kMaxTipW, std::max(80.0f, tm.widthIncludingTrailingWhitespace + 2.0f));
            text_h = std::max(18.0f, tm.height + 2.0f);
        }
    }
    auto tr = logic::compute_tooltip_rect(mouse_dip_.x, mouse_dip_.y, text_w + 20.0f, text_h + 14.0f, sz.width, sz.height);
    D2D1_RECT_F tip_rc{tr.left, tr.top, tr.right, tr.bottom};
    fill_rrect({tip_rc.left + 2.0f, tip_rc.top + 3.0f, tip_rc.right + 2.0f, tip_rc.bottom + 3.0f},
               7.0f, D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.45f * alpha));
    fill_rrect(tip_rc, 8.0f, D2D1::ColorF(theme::kElevated.r, theme::kElevated.g, theme::kElevated.b, 0.98f * alpha));
    draw_rrect(tip_rc, 8.0f, D2D1::ColorF(theme::kHairline.r, theme::kHairline.g, theme::kHairline.b, theme::kHairline.a * alpha));
    D2D1_COLOR_F txt_col{theme::kText.r, theme::kText.g, theme::kText.b, alpha};
    if (tip_layout) {
        brush_->SetColor(txt_col);
        rt_->DrawTextLayout({tip_rc.left + 10.0f, tip_rc.top + 7.0f}, tip_layout.ptr, brush_.ptr);
    } else {
        draw_text(std::wstring(tip), font_small_.ptr,
                  {tip_rc.left + 10.0f, tip_rc.top + 7.0f, tip_rc.right - 10.0f, tip_rc.bottom - 7.0f}, txt_col);
    }
}

} // namespace maxopt
