#include "ui/window.hpp"
#include "ui/window_internal.hpp"
#include "core/pure_logic.hpp"
#include "core/version.hpp"

#include <algorithm>
#include <cmath>

namespace maxopt {
using namespace ui_detail;

void MainWindow::fill_rrect(D2D1_RECT_F r, float, D2D1_COLOR_F col) {
    brush_->SetColor(col);
    rt_->FillRectangle(r, brush_.ptr);
}

void MainWindow::draw_rrect(D2D1_RECT_F r, float, D2D1_COLOR_F col) {
    brush_->SetColor(col);
    rt_->DrawRectangle({r.left + 0.5f, r.top + 0.5f, r.right - 0.5f, r.bottom - 0.5f}, brush_.ptr, 1.0f);
}

void MainWindow::draw_hud_brackets(D2D1_RECT_F r, float len, D2D1_COLOR_F col, float stroke) {
    float l = std::min(len, std::min((r.right - r.left) * 0.35f, (r.bottom - r.top) * 0.35f));
    if (l < 2.0f) return;
    brush_->SetColor(col);
    float o = stroke * 0.5f;
    rt_->DrawLine({r.left, r.top + o}, {r.left + l, r.top + o}, brush_.ptr, stroke);
    rt_->DrawLine({r.left + o, r.top}, {r.left + o, r.top + l}, brush_.ptr, stroke);
    rt_->DrawLine({r.right - l, r.top + o}, {r.right, r.top + o}, brush_.ptr, stroke);
    rt_->DrawLine({r.right - o, r.top}, {r.right - o, r.top + l}, brush_.ptr, stroke);
    rt_->DrawLine({r.left, r.bottom - o}, {r.left + l, r.bottom - o}, brush_.ptr, stroke);
    rt_->DrawLine({r.left + o, r.bottom - l}, {r.left + o, r.bottom}, brush_.ptr, stroke);
    rt_->DrawLine({r.right - l, r.bottom - o}, {r.right, r.bottom - o}, brush_.ptr, stroke);
    rt_->DrawLine({r.right - o, r.bottom - l}, {r.right - o, r.bottom}, brush_.ptr, stroke);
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

void MainWindow::draw_text(const std::wstring& txt, IDWriteTextFormat* fmt, D2D1_RECT_F r, D2D1_COLOR_F col) {
    brush_->SetColor(col);
    rt_->DrawTextW(txt.c_str(), static_cast<UINT32>(txt.size()), fmt, r, brush_.ptr);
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
    fill_rrect(dr, 0.0f, fill_col);
    if (!pressed) {
        brush_->SetColor(theme::kTopHighlight);
        rt_->DrawLine({dr.left + 1.0f, dr.top + 1.5f}, {dr.right - 1.0f, dr.top + 1.5f}, brush_.ptr, 1.0f);
    }
    draw_rrect(dr, 0.0f, lerp_color(base_border, hover_border, ht));
    if (ht > 0.15f) {
        D2D1_COLOR_F tick_col = is_green ? theme::kGreen : (is_amber ? theme::kAmber : (is_red ? theme::kRed : theme::kText));
        tick_col.a = ht * 0.72f;
        draw_hud_brackets(dr, 4.5f, tick_col, 1.25f);
    }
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

void MainWindow::render() {
    if (!ensure_render_target()) return;

    rt_->BeginDraw();
    rt_->Clear(theme::kBg);
    hits_.clear();
    visible_tweak_indices_.clear();
    hovered_hit_key_ = 0;
    hovered_card_idx_ = -1;

    const D2D1_SIZE_F sz = rt_->GetSize();
    const bool modal_open = (update_progress_.load() >= 0.0f || info_modal_idx_ >= 0 || confirm_modal_idx_ >= 0 || about_modal_open_ || log_modal_open_ || whats_new_modal_open_);
    const float bottom_bar_h = kFooterH + (reboot_banner_visible_.load() ? kRebootH : 0.0f);

    brush_->SetColor(theme::kRail);
    rt_->FillRectangle(D2D1::RectF(0, 0, kRailW, sz.height - kFooterH), brush_.ptr);

    brush_->SetColor(theme::kBorder);
    rt_->DrawLine({kRailW, kTitleH}, {sz.width, kTitleH}, brush_.ptr, 1.0f);
    rt_->DrawLine({kRailW, 0}, {kRailW, sz.height - kFooterH}, brush_.ptr, 1.0f);
    rt_->DrawLine({0, sz.height - kFooterH}, {sz.width, sz.height - kFooterH}, brush_.ptr, 1.0f);

    // Sharp Tactical HUD Brand Card at top of the left rail (zero rounded corners)
    D2D1_RECT_F brand_box{12.0f, 12.0f, kRailW - 12.0f, 156.0f};
    bool brand_hot = !modal_open && pt_in_rect(mouse_dip_, brand_box);
    float mid_b = (brand_box.left + brand_box.right) * 0.5f;

    // Outer sharp dark frame & recessed inner HUD plate
    brush_->SetColor(theme::hex(0x0B0E14));
    rt_->FillRectangle(brand_box, brush_.ptr);
    D2D1_RECT_F inner_b{brand_box.left + 4.0f, brand_box.top + 4.0f, brand_box.right - 4.0f, brand_box.bottom - 4.0f};
    brush_->SetColor(brand_hot ? theme::kCardHover : theme::kCard);
    rt_->FillRectangle(inner_b, brush_.ptr);

    // Subtle technical grid & top ruler ticks inside the HUD plate
    brush_->SetColor(theme::hex(0x334155, 0.20f));
    for (float gx = inner_b.left + 28.0f; gx < inner_b.right - 8.0f; gx += 28.0f) {
        rt_->DrawLine({gx, inner_b.top}, {gx, inner_b.bottom}, brush_.ptr, 0.75f);
    }
    for (float gy = inner_b.top + 28.0f; gy < inner_b.bottom - 8.0f; gy += 28.0f) {
        rt_->DrawLine({inner_b.left, gy}, {inner_b.right, gy}, brush_.ptr, 0.75f);
    }
    brush_->SetColor(theme::hex(0x64748B, 0.35f));
    for (float tx = mid_b - 48.0f; tx <= mid_b + 48.0f; tx += 8.0f) {
        float th = (std::fabs(tx - mid_b) < 1.0f || std::fabs(std::fmod(tx - mid_b, 24.0f)) < 1.0f) ? 5.0f : 3.0f;
        rt_->DrawLine({tx, inner_b.top + 1.0f}, {tx, inner_b.top + 1.0f + th}, brush_.ptr, 1.0f);
    }

    // Crisp outer border & inner hairline
    brush_->SetColor(brand_hot ? theme::kBorderStrong : theme::kBorder);
    rt_->DrawRectangle({brand_box.left + 0.5f, brand_box.top + 0.5f, brand_box.right - 0.5f, brand_box.bottom - 0.5f}, brush_.ptr, 1.0f);
    brush_->SetColor(theme::hex(0x334155, 0.45f));
    rt_->DrawRectangle({inner_b.left + 0.5f, inner_b.top + 0.5f, inner_b.right - 0.5f, inner_b.bottom - 0.5f}, brush_.ptr, 1.0f);

    // Tactical sharp L-corner brackets
    const float brk = 10.0f;
    brush_->SetColor(brand_hot ? theme::kText : theme::kBorderStrong);
    rt_->DrawLine({brand_box.left, brand_box.top + 0.75f}, {brand_box.left + brk, brand_box.top + 0.75f}, brush_.ptr, 1.5f);
    rt_->DrawLine({brand_box.left + 0.75f, brand_box.top}, {brand_box.left + 0.75f, brand_box.top + brk}, brush_.ptr, 1.5f);
    rt_->DrawLine({brand_box.right - brk, brand_box.top + 0.75f}, {brand_box.right, brand_box.top + 0.75f}, brush_.ptr, 1.5f);
    rt_->DrawLine({brand_box.right - 0.75f, brand_box.top}, {brand_box.right - 0.75f, brand_box.top + brk}, brush_.ptr, 1.5f);
    rt_->DrawLine({brand_box.left, brand_box.bottom - 0.75f}, {brand_box.left + brk, brand_box.bottom - 0.75f}, brush_.ptr, 1.5f);
    rt_->DrawLine({brand_box.left + 0.75f, brand_box.bottom - brk}, {brand_box.left + 0.75f, brand_box.bottom}, brush_.ptr, 1.5f);
    rt_->DrawLine({brand_box.right - brk, brand_box.bottom - 0.75f}, {brand_box.right, brand_box.bottom - 0.75f}, brush_.ptr, 1.5f);
    rt_->DrawLine({brand_box.right - 0.75f, brand_box.bottom - brk}, {brand_box.right - 0.75f, brand_box.bottom}, brush_.ptr, 1.5f);

    // Top-left accent notch, bottom-right amber notch & top/bottom center accent bars
    brush_->SetColor(theme::kGreen);
    rt_->FillRectangle({brand_box.left + 2.0f, brand_box.top + 2.0f, brand_box.left + 7.0f, brand_box.top + 7.0f}, brush_.ptr);
    rt_->FillRectangle({mid_b - 22.0f, brand_box.top, mid_b + 22.0f, brand_box.top + 2.0f}, brush_.ptr);
    brush_->SetColor(D2D1::ColorF(theme::kGreen.r, theme::kGreen.g, theme::kGreen.b, 0.7f));
    rt_->FillRectangle({mid_b - 18.0f, brand_box.bottom - 2.0f, mid_b + 18.0f, brand_box.bottom}, brush_.ptr);
    brush_->SetColor(theme::kAmber);
    rt_->FillRectangle({brand_box.right - 7.0f, brand_box.bottom - 7.0f, brand_box.right - 2.0f, brand_box.bottom - 2.0f}, brush_.ptr);

    // Centered emblem with subtle HUD halo ring
    const float logo_cy = brand_box.top + 44.0f;
    brush_->SetColor(D2D1::ColorF(theme::kGreen.r, theme::kGreen.g, theme::kGreen.b, brand_hot ? 0.22f : 0.12f));
    rt_->DrawEllipse(D2D1::Ellipse({mid_b, logo_cy}, 35.5f, 35.5f), brush_.ptr, 1.5f);
    draw_app_logo({mid_b - 33.0f, logo_cy - 33.0f, mid_b + 33.0f, logo_cy + 33.0f});

    // Centered Title, Accented Subtitle with flanking lines, and Micro Tagline
    draw_text(L"FuckWindowsBai", font_brand_.ptr,
              {inner_b.left + 4.0f, brand_box.top + 81.0f, inner_b.right - 4.0f, brand_box.top + 105.0f}, theme::kText);

    const float sub_mid_y = brand_box.top + 114.0f;
    brush_->SetColor(D2D1::ColorF(theme::kGreen.r, theme::kGreen.g, theme::kGreen.b, 0.45f));
    rt_->DrawLine({inner_b.left + 12.0f, sub_mid_y}, {mid_b - 64.0f, sub_mid_y}, brush_.ptr, 1.0f);
    rt_->DrawLine({mid_b + 64.0f, sub_mid_y}, {inner_b.right - 12.0f, sub_mid_y}, brush_.ptr, 1.0f);
    draw_text(L"WINDOWS OPTIMIZER", font_brand_sub_.ptr,
              {inner_b.left + 4.0f, brand_box.top + 105.0f, inner_b.right - 4.0f, brand_box.top + 123.0f}, theme::kGreen);

    draw_text(L"ONE-TIME RUN  \u2022  MAX ENGINE", font_brand_micro_.ptr,
              {inner_b.left + 4.0f, brand_box.top + 122.0f, inner_b.right - 4.0f, brand_box.bottom - 6.0f}, theme::kMuted);
    hits_.push_back({brand_box, 11, 0});

    // Top Bar: Status pills on left, Global Search (Ctrl+F) in center, Update + window controls on right
    D2D1_RECT_F pill{kRailW + 14, 15, kRailW + 114, 39};
    fill_rrect(pill, 6.0f, theme::kGreenBg);
    draw_rrect(pill, 6.0f, theme::kGreen);
    draw_text(L"Vanguard-Safe", font_badge_.ptr, pill, theme::kGreen);

    D2D1_RECT_F ver_pill{kRailW + 122, 15, kRailW + 180, 39};
    bool ver_hot = !modal_open && pt_in_rect(mouse_dip_, ver_pill);
    fill_rrect(ver_pill, 6.0f, ver_hot ? theme::kCardHover : theme::kCard);
    draw_rrect(ver_pill, 6.0f, ver_hot ? theme::kText : theme::kBorder);
    draw_text(std::wstring(L"v") + kAppVersion, font_badge_.ptr, ver_pill, ver_hot ? theme::kText : theme::kMuted);
    hits_.push_back({ver_pill, 36, 0});

    auto draw_btn = [&](D2D1_RECT_F r, const std::wstring& label, D2D1_COLOR_F bg, D2D1_COLOR_F fg,
                        int kind, int param, bool clip_to_view = false) {
        this->draw_btn(r, label, bg, fg, kind, param, modal_open, bottom_bar_h, sz, clip_to_view);
    };

    int procs = engine_.live_process_count();
    D2D1_RECT_F proc_pill{kRailW + 186, 15, kRailW + 286, 39};
    fill_rrect(proc_pill, 0.0f, theme::kCard);
    draw_rrect(proc_pill, 0.0f, theme::kBorder);
    draw_text(L"Procs: " + std::to_wstring(procs), font_badge_.ptr, proc_pill, theme::kSubtleText);

    draw_btn({kRailW + 292, 15, kRailW + 398, 39},
             advanced_mode_ ? L"Advanced Mode" : L"Simple Mode",
             advanced_mode_ ? theme::kAmberBg : theme::kGreenBg,
             advanced_mode_ ? theme::kAmber : theme::kGreen, 66, 0);

    UpdateInfo uinfo;
    {
        std::lock_guard lock(ui_mtx_);
        uinfo = update_info_;
    }

    float right_x = sz.width - 14.0f;
    draw_btn({right_x - 32, 12, right_x, 42}, L"X", theme::kCard, theme::kMuted, 8, 0);
    right_x -= 38.0f;
    draw_btn({right_x - 32, 12, right_x, 42}, L"_", theme::kCard, theme::kMuted, 7, 0);
    right_x -= 38.0f;

    std::wstring upd_label = uinfo.available ? (L"Update " + uinfo.latest_version) : L"Check Update";
    draw_btn({right_x - 112, 12, right_x, 42}, upd_label,
             uinfo.available ? theme::kGreenBg : theme::kCard,
             uinfo.available ? theme::kGreen : theme::kText, 10, 0);
    right_x -= 122.0f;

    // Amber Drift count pill in Top Bar when Windows resets any applied baseline tweaks
    const size_t top_drift = engine_.drifted_count();
    float search_l = kRailW + 406.0f;
    if (top_drift > 0) {
        draw_btn({kRailW + 404.0f, 15.0f, kRailW + 478.0f, 39.0f},
                 L"Drift: " + std::to_wstring(top_drift),
                 theme::kAmberBg, theme::kAmber, 48, 0);
        search_l = kRailW + 486.0f;
    }

    // Compact Global Search Box (Ctrl+F) in Top Bar
    float search_r = std::min(right_x, search_l + 260.0f);
    if (search_r - search_l >= 110.0f) {
        D2D1_RECT_F sbox{search_l, 13, search_r, 41};
        fill_rrect(sbox, 6.0f, theme::kCard);
        draw_rrect(sbox, 6.0f, (search_focused_ || !search_query_.empty()) ? theme::kBorderStrong : theme::kBorder);
        std::wstring stxt = search_query_.empty()
            ? (search_focused_ ? L"|" : L"Search tweaks (Ctrl+F)...")
            : (search_query_ + (search_focused_ ? L"|" : L""));
        draw_text(stxt, font_small_.ptr, {sbox.left + 9, sbox.top + 5, sbox.right - 24, sbox.bottom - 3},
                  search_query_.empty() ? theme::kMuted : theme::kText);
        hits_.push_back({sbox, 23, 0});
        if (!search_query_.empty()) {
            draw_btn({sbox.right - 22, sbox.top + 4, sbox.right - 4, sbox.bottom - 4}, L"x", theme::kBg, theme::kMuted, 24, 0);
        }
    }

    // Gather live counts for the 4 categorized nav items & 8 categories
    auto items = engine_.snapshot_views();
    auto startup_items = engine_.snapshot_startup();
    auto appx_items = engine_.snapshot_appx();
    auto task_items = engine_.snapshot_tasks();
    auto repair_items = engine_.snapshot_troubleshooter();

    int cat_total[8]{};
    int cat_applied[8]{};
    int cat_rec_total[8]{};
    int cat_rec_applied[8]{};
    int total_all = 0, applied_all = 0, perf_tot = 0, perf_app = 0, deb_tot = 0, deb_app = 0;
    int reboot_cnt = 0;
    for (const auto& tv : items) {
        int c = static_cast<int>(tv.category);
        bool done = (tv.state == TweakState::Applied || tv.state == TweakState::RebootNeeded);
        ++total_all;
        if (done) ++applied_all;
        if (tv.state == TweakState::RebootNeeded) ++reboot_cnt;
        if (c >= 0 && c < 8) {
            cat_total[c]++;
            if (done) cat_applied[c]++;
            if (!tv.is_optional) {
                cat_rec_total[c]++;
                if (done) cat_rec_applied[c]++;
            }
            if (c <= 3) { perf_tot++; if (done) perf_app++; }
            else        { deb_tot++;  if (done) deb_app++; }
        }
    }

    // 4-item Categorized Left Navigation Rail
    float nav_y = 168.0f;
    draw_text(L"SECTIONS", font_group_.ptr, {22, nav_y, kRailW - 14, nav_y + 16.0f}, theme::kMuted);
    nav_y += 22.0f;

    const bool in_search_mode = (!search_query_.empty() || filter_mode_ != 0);
    for (int slot = 0; slot < kNavCount; ++slot) {
        const int i = kNavDisplayOrder[slot];
        D2D1_RECT_F nr{12, nav_y, kRailW - 12, nav_y + 42.0f};
        bool sel = (!in_search_mode && selected_nav_ == i);
        bool hot = !modal_open && pt_in_rect(mouse_dip_, nr);
        uint64_t nkey = make_hit_key(1, i);
        if (hot) hovered_hit_key_ = nkey;
        float nht = 0.0f;
        if (auto it = hover_alphas_.find(nkey); it != hover_alphas_.end()) nht = it->second;
        else if (hot) nht = 0.25f;

        if (sel || nht > 0.01f) {
            D2D1_COLOR_F nbg = sel ? theme::kCardHover : lerp_color(theme::kRail, theme::kCard, nht);
            fill_rrect(nr, 0.0f, nbg);
            draw_rrect(nr, 0.0f, sel ? theme::kBorderStrong : lerp_color(theme::kRail, theme::kBorder, nht));
        }
        if (sel && nav_indicator_y_ < 0.0f) {
            nav_indicator_y_ = nr.top + 7.0f;
        }
        D2D1_COLOR_F ntxt = sel ? theme::kText : lerp_color(theme::kMuted, theme::kText, nht * 0.7f);
        draw_text(kNavLabels[i], font_body_.ptr, {nr.left + 14, nr.top + 10, nr.right - 58, nr.bottom - 6}, ntxt);

        std::wstring cnt;
        bool all_done = false;
        if (i == kNavHome) {
            cnt = L"Start";
            all_done = (applied_all > 0);
        } else if (i == kNavPerf) {
            cnt = std::to_wstring(perf_app) + L"/" + std::to_wstring(perf_tot);
            all_done = (perf_tot > 0 && perf_app == perf_tot);
        } else if (i == kNavDebloat) {
            cnt = std::to_wstring(deb_app) + L"/" + std::to_wstring(deb_tot);
            all_done = (deb_tot > 0 && deb_app == deb_tot);
        } else if (i == kNavTools) {
            cnt = std::to_wstring(repair_items.size()) + L" fix";
        } else {
            cnt = std::to_wstring(applied_all) + L"/" + std::to_wstring(total_all);
            all_done = (total_all > 0 && applied_all == total_all);
        }
        draw_text(cnt, font_badge_.ptr, {nr.right - 58, nr.top + 10, nr.right - 6, nr.bottom - 10}, all_done ? theme::kGreen : theme::kMuted);
        hits_.push_back({nr, 1, i});
        nav_y += 48.0f;
    }
    if (!in_search_mode && nav_indicator_y_ >= 0.0f) {
        float iy = logic::snap_px(nav_indicator_y_, static_cast<float>(dpi_));
        brush_->SetColor(theme::kGreen);
        rt_->FillRectangle({12.0f, iy, 15.5f, iy + 28.0f}, brush_.ptr);
    }

    // Sidebar Bottom Quick Controls (Export/Import Profile)
    const float rail_bot_top = sz.height - kFooterH - 52.0f;
    if (rail_bot_top > nav_y + 12.0f) {
        brush_->SetColor(theme::kBorder);
        rt_->DrawLine({14.0f, rail_bot_top}, {kRailW - 14.0f, rail_bot_top}, brush_.ptr, 1.0f);

        float py = rail_bot_top + 12.0f;
        float half_w = (kRailW - 30.0f) * 0.5f;
        draw_btn({12.0f, py, 12.0f + half_w, py + 28.0f}, L"Export Profile", theme::kCard, theme::kSubtleText, 20, 0);
        draw_btn({18.0f + half_w, py, kRailW - 12.0f, py + 28.0f}, L"Import Profile", theme::kCard, theme::kSubtleText, 21, 0);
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

    auto draw_tweak_card = [&](const TweakView& tv) {
        visible_tweak_indices_.push_back(static_cast<int>(tv.index));
        float y = kTitleH + content_y - snapped_scroll_y;
        D2D1_RECT_F cr{card_l, y, card_r, y + card_h};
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

            fill_rrect(cr, 0.0f, card_bg);
            // Subtle machined top inner highlight
            brush_->SetColor(theme::kTopHighlight);
            rt_->DrawLine({cr.left + 1.0f, cr.top + 1.5f}, {cr.right - 1.0f, cr.top + 1.5f}, brush_.ptr, 1.0f);

            // Sharp left status accent rail (widens smoothly on hover)
            float rail_w = logic::lerp_float(3.0f, 4.5f, hi);
            brush_->SetColor(rail_col);
            rt_->FillRectangle({cr.left, cr.top, cr.left + rail_w, cr.bottom}, brush_.ptr);

            // Active running laser scanner across top edge of card
            if (is_running) {
                float cw = cr.right - cr.left;
                float scan_w = cw * 0.28f;
                float phase = static_cast<float>(std::fmod(now_ms, 950.0)) / 950.0f;
                float sl = cr.left + (cw + scan_w) * phase - scan_w;
                float cl = std::max(cr.left, sl);
                float crx = std::min(cr.right, sl + scan_w);
                if (crx > cl) {
                    brush_->SetColor(D2D1::ColorF(theme::kGreen.r, theme::kGreen.g, theme::kGreen.b, 0.14f));
                    rt_->FillRectangle({cl, cr.top, crx, cr.bottom}, brush_.ptr);
                    brush_->SetColor(theme::kGreen);
                    rt_->FillRectangle({cl, cr.top, crx, cr.top + 2.5f}, brush_.ptr);
                }
            } else if (is_flashing && sweep.sweep_alpha > 0.01f) {
                // Satisfying horizontal light-sweep beam gliding across card on completion
                float cw = cr.right - cr.left;
                float beam_w = cw * 0.30f;
                float bl = cr.left + (cw + beam_w) * sweep.sweep_pos - beam_w;
                float cl = std::max(cr.left, bl);
                float crx = std::min(cr.right, bl + beam_w);
                if (crx > cl) {
                    brush_->SetColor(D2D1::ColorF(glow_col.r, glow_col.g, glow_col.b, sweep.sweep_alpha * 0.42f));
                    rt_->FillRectangle({cl, cr.top, crx, cr.bottom}, brush_.ptr);
                    brush_->SetColor(D2D1::ColorF(glow_col.r, glow_col.g, glow_col.b, sweep.sweep_alpha * 1.4f));
                    rt_->FillRectangle({cl, cr.top, crx, cr.top + 2.0f}, brush_.ptr);
                }
            }

            brush_->SetColor(card_border);
            rt_->DrawRectangle({cr.left + 0.5f, cr.top + 0.5f, cr.right - 0.5f, cr.bottom - 0.5f},
                               brush_.ptr, (is_running || is_flashing) ? 1.5f : 1.0f);
            if (hi > 0.15f || is_flashing) {
                D2D1_COLOR_F bcol = is_flashing ? glow_col : (tv.state == TweakState::Applied ? theme::kGreen : theme::kBorderStrong);
                bcol.a = is_flashing ? (0.35f + 0.65f * sweep.border_alpha) : (hi * 0.85f);
                draw_hud_brackets(cr, 7.0f, bcol, 1.5f);
            }

            const float text_r = cr.right - 224.0f;
            draw_text(tv.name, font_title_.ptr, {cr.left + 18.0f, cr.top + 10.0f, text_r, cr.top + 34.0f}, theme::kText);
            draw_text(tv.description, font_small_.ptr, {cr.left + 18.0f, cr.top + 36.0f, text_r, cr.top + 74.0f}, theme::kMuted);

            // Bottom-left status badge row + animated checkmark + concise live detail
            float px = cr.left + 18.0f;
            const float py = cr.bottom - 30.0f;
            const float ph = 22.0f;
            const bool show_chk = (!is_running && tv.state == TweakState::Applied);
            float st_w = (tv.state == TweakState::RebootNeeded) ? 104.0f
                       : (is_running ? 88.0f : (show_chk ? 80.0f : 68.0f));
            D2D1_RECT_F badge{px, py, px + st_w, py + ph};
            fill_rrect(badge, 0.0f, is_running ? theme::kGreenBg : st_bg);
            draw_rrect(badge, 0.0f, is_running ? theme::kGreen : (tv.state == TweakState::Default ? theme::kBorder : st_col));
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
                fill_rrect(imp_rc, 0.0f, theme::kBg);
                draw_rrect(imp_rc, 0.0f, theme::kBorderStrong);
                draw_text(std::wstring(imp), font_badge_.ptr, imp_rc, theme::kSubtleText);
                px += imp_w + 8.0f;
            }
            if (tv.is_optional) {
                D2D1_RECT_F opt_rc{px, py, px + 114.0f, py + ph};
                fill_rrect(opt_rc, 0.0f, theme::kAmberBg);
                draw_rrect(opt_rc, 0.0f, theme::kAmber);
                draw_text(L"Caution: Optional", font_badge_.ptr, opt_rc, theme::kAmber);
                px += 122.0f;
            }

            if (text_r - px > 60.0f) {
                draw_text(is_running ? L"Applying changes..." : tv.detail, font_small_.ptr,
                          {px + 2.0f, py + 2.0f, text_r, py + ph + 2.0f}, is_running ? theme::kText : theme::kMuted);
            }

            // Sharp tactical action button group aligned on the right: [Apply/Applied] [Revert] [?]
            const float btn_y1 = cr.top + (card_h - 32.0f) * 0.5f;
            const float btn_y2 = btn_y1 + 32.0f;
            const bool card_applied = (tv.state == TweakState::Applied);
            D2D1_RECT_F apply_rc{cr.right - 208.0f, btn_y1, cr.right - 126.0f, btn_y2};
            bool apply_hot = !modal_open && pt_in_rect(mouse_dip_, apply_rc);
            std::wstring apply_lbl = is_running ? L"Running" : (card_applied ? (apply_hot ? L"Re-Apply" : L"Applied") : L"Apply");
            draw_btn(apply_rc, apply_lbl,
                     card_applied ? theme::kGreenBg : theme::kBtnPrimary,
                     card_applied ? theme::kGreen : theme::kText, 2, static_cast<int>(tv.index), true);
            draw_btn({cr.right - 118.0f, btn_y1, cr.right - 52.0f, btn_y2}, L"Revert",
                     theme::kBg, theme::kMuted, 3, static_cast<int>(tv.index), true);
            draw_btn({cr.right - 44.0f, btn_y1, cr.right - 14.0f, btn_y2}, L"?",
                     theme::kBg, theme::kSubtleText, 9, static_cast<int>(tv.index), true);
        }
        content_y += card_h + 10.0f;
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
    // ==================== 4. QUICK START HOME (Newbie-Friendly Guided Setup & Goal Presets) ====================
    else if (selected_nav_ == kNavHome) {
        auto sys = engine_.system_summary();
        int rec_total = 0, rec_done = 0;
        for (const auto& tv : items) {
            if (tv.is_optional) continue;
            ++rec_total;
            if (tv.state == TweakState::Applied || tv.state == TweakState::RebootNeeded) ++rec_done;
        }
        float ratio = logic::compute_progress_ratio(rec_done, rec_total);
        target_safe_ratio_ = ratio;
        if (smooth_safe_ratio_ < 0.0f) smooth_safe_ratio_ = ratio;
        else if (std::fabs(smooth_safe_ratio_ - target_safe_ratio_) > 0.002f) request_anim_frame();

        const bool step1_done = engine_.has_backup_snapshot() || applied_all > 0;
        const bool step2_done = (applied_all > 0);
        const bool step3_done = (applied_all > 0 && !reboot_banner_visible_.load());

        // Guided 3-Step First-Run Strip: 1. Backup -> 2. Optimize -> 3. Reboot
        float gy = kTitleH + content_y - snapped_scroll_y;
        D2D1_RECT_F guide_rc{card_l, gy, card_r, gy + 64.0f};
        if (guide_rc.bottom >= kTitleH && guide_rc.top <= sz.height - bottom_bar_h) {
            fill_rrect(guide_rc, 0.0f, theme::kCard);
            draw_rrect(guide_rc, 0.0f, theme::kBorderStrong);
            draw_hud_brackets(guide_rc, 8.0f, theme::kGreen, 1.5f);

            const wchar_t* step_titles[3] = {L"1. Create Backup", L"2. Apply Preset", L"3. Reboot PC"};
            const bool step_done[3] = {step1_done, step2_done, step3_done};
            float seg_w = (guide_rc.right - guide_rc.left - 32.0f) / 3.0f;
            for (int si = 0; si < 3; ++si) {
                float sx = guide_rc.left + 16.0f + seg_w * static_cast<float>(si);
                D2D1_RECT_F sr{sx, guide_rc.top + 12.0f, sx + seg_w - 10.0f, guide_rc.bottom - 12.0f};
                fill_rrect(sr, 0.0f, step_done[si] ? theme::kGreenBg : theme::kBg);
                draw_rrect(sr, 0.0f, step_done[si] ? theme::kGreen : theme::kBorder);
                if (step_done[si]) {
                    draw_animated_checkmark({sr.left + 16.0f, (sr.top + sr.bottom) * 0.5f}, 11.0f, 1.0f, theme::kGreen, 2.0f);
                } else {
                    brush_->SetColor(theme::kBorderStrong);
                    rt_->DrawRectangle({sr.left + 11.0f, (sr.top + sr.bottom) * 0.5f - 5.0f,
                                        sr.left + 21.0f, (sr.top + sr.bottom) * 0.5f + 5.0f}, brush_.ptr, 1.25f);
                }
                draw_text(step_titles[si], font_body_.ptr, {sr.left + 30.0f, sr.top + 9.0f, sr.right - 8.0f, sr.bottom - 6.0f},
                          step_done[si] ? theme::kGreen : theme::kText);
            }
        }
        content_y += 76.0f;

        auto draw_home_card = [&](const wchar_t* title, const wchar_t* desc, D2D1_COLOR_F acc,
                                  const std::function<void(D2D1_RECT_F)>& body_fn, float h) {
            float cy = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F cr{card_l, cy, card_r, cy + h};
            if (cr.bottom >= kTitleH && cr.top <= sz.height - bottom_bar_h) {
                fill_rrect(cr, 0.0f, theme::kCard);
                brush_->SetColor(theme::kTopHighlight);
                rt_->DrawLine({cr.left + 1.0f, cr.top + 1.5f}, {cr.right - 1.0f, cr.top + 1.5f}, brush_.ptr, 1.0f);
                draw_rrect(cr, 0.0f, theme::kBorder);
                brush_->SetColor(acc);
                rt_->FillRectangle({cr.left, cr.top, cr.left + 3.5f, cr.bottom}, brush_.ptr);
                draw_text(title, font_title_.ptr, {cr.left + 18.0f, cr.top + 10.0f, cr.right - 20.0f, cr.top + 36.0f}, theme::kText);
                draw_text(desc, font_small_.ptr, {cr.left + 18.0f, cr.top + 36.0f, cr.right - 20.0f, cr.top + 58.0f}, theme::kMuted);
                body_fn(cr);
            }
            content_y += h + 12.0f;
        };

        // Block 1: Backup & Safety
        draw_home_card(
            L"Step 1: Protect Your PC Before Making Changes",
            L"Creates a Windows System Restore Point and local JSON snapshot so you can undo everything in one click.",
            theme::kSubtleText,
            [&](D2D1_RECT_F cr) {
                draw_btn({cr.left + 18.0f, cr.bottom - 40.0f, cr.left + 206.0f, cr.bottom - 10.0f},
                         L"Create Restore Point", theme::kBtnPrimary, theme::kText, 4, 0, true);
                draw_btn({cr.left + 216.0f, cr.bottom - 40.0f, cr.left + 394.0f, cr.bottom - 10.0f},
                         L"Open System Restore", theme::kBg, theme::kSubtleText, 44, 0, true);
                draw_text(sys.hardware_profile_tag() + L"  |  " + sys.one_line(), font_small_.ptr,
                          {cr.left + 408.0f, cr.bottom - 34.0f, cr.right - 16.0f, cr.bottom - 12.0f}, theme::kMuted);
            }, 110.0f);

        // Block 2: Goal-Based Presets
        draw_home_card(
            L"Step 2: Pick an Optimization Goal (100% Reversible)",
            L"Balanced Gaming keeps Memory Compression & full IDM download speeds. Competitive adds low-latency network & GPU tweaks.",
            theme::kGreen,
            [&](D2D1_RECT_F cr) {
                std::wstring plbl = L"Optimization Status: " + std::to_wstring(rec_done) + L" / " +
                                    std::to_wstring(rec_total) + L" safe tweaks active (" +
                                    std::to_wstring(static_cast<int>(ratio * 100.0f)) + L"%)";
                draw_text(plbl, font_small_.ptr, {cr.left + 18.0f, cr.top + 62.0f, cr.left + 350.0f, cr.top + 84.0f}, theme::kText);
                D2D1_RECT_F pbg{cr.left + 356.0f, cr.top + 67.0f, cr.right - 18.0f, cr.top + 79.0f};
                fill_rrect(pbg, 0.0f, theme::kBg);
                draw_rrect(pbg, 0.0f, theme::kBorder);
                float fw = (pbg.right - pbg.left) * std::clamp(smooth_safe_ratio_, 0.0f, 1.0f);
                if (fw > 2.0f) {
                    fill_rrect({pbg.left, pbg.top, pbg.left + fw, pbg.bottom}, 0.0f, theme::kGreen);
                }

                draw_btn({cr.left + 18.0f, cr.bottom - 42.0f, cr.left + 226.0f, cr.bottom - 10.0f},
                         L"Balanced Gaming (Safest)", theme::kGreenBg, theme::kGreen, 67, 0, true);
                draw_btn({cr.left + 236.0f, cr.bottom - 42.0f, cr.left + 444.0f, cr.bottom - 10.0f},
                         L"Competitive Low-Latency", theme::kBtnPrimary, theme::kText, 5, 0, true);
                draw_btn({cr.left + 454.0f, cr.bottom - 42.0f, cr.left + 644.0f, cr.bottom - 10.0f},
                         L"Restore Stock Windows", theme::kBg, theme::kMuted, 6, 0, true);
            }, 142.0f);

        // Block 3: Fix a Broken Feature & Quick Tools
        draw_home_card(
            L"Step 3: Fix a Broken Feature or Inspect System Health",
            L"Something acting up (Settings crash, slow IDM downloads, VALORANT VAN-81, high VRAM)? Jump straight to 31 one-click fixes.",
            theme::kAmber,
            [&](D2D1_RECT_F cr) {
                draw_btn({cr.left + 18.0f, cr.bottom - 40.0f, cr.left + 226.0f, cr.bottom - 10.0f},
                         L"Open 31-Fix Troubleshooter", theme::kAmberBg, theme::kAmber, 68, 0, true);
                draw_btn({cr.left + 236.0f, cr.bottom - 40.0f, cr.left + 436.0f, cr.bottom - 10.0f},
                         L"Shader Cleaner & Monitor", theme::kBtnPrimary, theme::kText, 69, 0, true);
                draw_btn({cr.left + 446.0f, cr.bottom - 40.0f, cr.left + 626.0f, cr.bottom - 10.0f},
                         L"Browse Individual Tweaks", theme::kBg, theme::kSubtleText, 1, kNavPerf, true);
            }, 110.0f);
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
            if (tv.is_optional) continue;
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
            draw_text(engine_.system_summary().one_line(), font_small_.ptr,
                      {hw_rc.left + 14.0f, hw_rc.top + 13.0f, hw_rc.right - 252.0f, hw_rc.bottom - 10.0f}, theme::kSubtleText);
            std::wstring plbl = L"Safe Gaming: " + std::to_wstring(rec_ok) + L" / " + std::to_wstring(rec_tot) +
                                L" (" + std::to_wstring(static_cast<int>(safe_ratio * 100.0f)) + L"%)";
            draw_text(plbl, font_small_.ptr, {hw_rc.right - 242.0f, hw_rc.top + 6.0f, hw_rc.right - 14.0f, hw_rc.top + 24.0f}, theme::kText);
            D2D1_RECT_F pbg{hw_rc.right - 242.0f, hw_rc.top + 28.0f, hw_rc.right - 14.0f, hw_rc.top + 36.0f};
            fill_rrect(pbg, 0.0f, theme::kBg);
            draw_rrect(pbg, 0.0f, theme::kBorder);
            float fw = (pbg.right - pbg.left) * disp_ratio;
            if (fw > 2.0f) {
                fill_rrect({pbg.left, pbg.top, pbg.left + fw, pbg.bottom}, 0.0f, theme::kGreen);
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
                fill_rrect(sbar, 0.0f, theme::kBg);
                draw_rrect(sbar, 0.0f, theme::kBorder);
                brush_->SetColor(theme::kGreen);
                rt_->FillRectangle({sbar.left, sbar.top, sbar.left + 3.0f, sbar.bottom}, brush_.ptr);
                draw_text(std::wstring(sub_sum), font_small_.ptr,
                          {sbar.left + 12.0f, sbar.top + 6.0f, sbar.right - 12.0f, sbar.bottom - 4.0f}, theme::kSubtleText);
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
                fill_rrect(hrc, 0.0f, theme::kBg);
                draw_rrect(hrc, 0.0f, theme::kBorder);
                draw_text(std::to_wstring(hidden_optional) + L" Caution/Optional tweak(s) hidden in Simple Mode.",
                          font_small_.ptr, {hrc.left + 14.0f, hrc.top + 11.0f, hrc.right - 200.0f, hrc.bottom - 8.0f}, theme::kMuted);
                draw_btn({hrc.right - 190.0f, hrc.top + 6.0f, hrc.right - 10.0f, hrc.bottom - 6.0f},
                         L"Show in Advanced Mode", theme::kAmberBg, theme::kAmber, 66, 0, true);
            }
            content_y += 48.0f;
        }
    }
    // ==================== 2. SYSTEM TOOLS (Health + Startup, AppX, Tasks, 31-Fix Troubleshooter, Monitor) ====================
    else if (selected_nav_ == kNavTools) {
        // Live System Health & Latency Readout strip
        float ly = kTitleH + content_y - snapped_scroll_y;
        D2D1_RECT_F hlth_rc{card_l, ly, card_r, ly + 42.0f};
        if (hlth_rc.bottom >= kTitleH && hlth_rc.top <= sz.height - bottom_bar_h) {
            fill_rrect(hlth_rc, 8.0f, theme::kBg);
            draw_rrect(hlth_rc, 8.0f, theme::kBorder);
            draw_text(engine_.system_summary().health_line(procs), font_small_.ptr,
                      {hlth_rc.left + 14, hlth_rc.top + 11, hlth_rc.right - 108, hlth_rc.bottom - 8}, theme::kSubtleText);
            draw_btn({hlth_rc.right - 98, hlth_rc.top + 7, hlth_rc.right - 10, hlth_rc.bottom - 7},
                     L"Refresh", theme::kCard, theme::kSubtleText, 47, 0, true);
        }
        content_y += 52.0f;

        float ty = kTitleH + content_y - snapped_scroll_y;
        if (ty + 40.0f >= kTitleH && ty <= sz.height - bottom_bar_h) {
            float avail_w = card_r - card_l;
            float sw = std::clamp((avail_w - 4.0f * 6.0f) / 5.0f, 118.0f, 160.0f);
            float tx = card_l;
            for (int s = 0; s < 5; ++s) {
                std::wstring slbl = kToolsSubLabels[s];
                if (s == 0) slbl += L" (" + std::to_wstring(startup_items.size()) + L")";
                else if (s == 1 && !appx_items.empty()) slbl += L" (" + std::to_wstring(appx_items.size()) + L")";
                else if (s == 2 && !task_items.empty()) slbl += L" (" + std::to_wstring(task_items.size()) + L")";
                else if (s == 3) slbl += L" (" + std::to_wstring(repair_items.size()) + L")";
                bool sel = (tools_sub_ == s);
                draw_btn({tx, ty, tx + sw, ty + 34.0f}, slbl,
                         sel ? (s == 3 ? theme::kAmberBg : theme::kBtnPrimary) : theme::kCard,
                         sel ? (s == 3 ? theme::kAmber : theme::kText) : theme::kMuted, 39, s, true);
                tx += sw + 6.0f;
            }
        }
        content_y += 46.0f;

        if (tools_sub_ == 0) {
            float by = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F banner{card_l, by, card_r, by + 62.0f};
            if (banner.bottom >= kTitleH && banner.top <= sz.height - bottom_bar_h) {
                fill_rrect(banner, 8.0f, theme::kCard);
                draw_rrect(banner, 8.0f, theme::kBorder);
                draw_text(L"Startup Manager (Autoruns - Task Manager Synced)", font_title_.ptr,
                          {banner.left + 14, banner.top + 6, banner.right - 340, banner.top + 30}, theme::kText);
                draw_text(L"All startup apps & services are shown (including Vanguard, Defender, drivers & FuckWindowsBai). Disable All Safe skips System/AC items.",
                          font_small_.ptr, {banner.left + 14, banner.top + 32, banner.right - 340, banner.bottom - 6}, theme::kMuted);
                draw_btn({banner.right - 328, banner.top + 15, banner.right - 208, banner.top + 45}, L"Disable All Safe", theme::kBtnPrimary, theme::kText, 17, 0, true);
                draw_btn({banner.right - 200, banner.top + 15, banner.right - 104, banner.top + 45}, L"Enable All", theme::kCard, theme::kText, 18, 0, true);
                draw_btn({banner.right - 96, banner.top + 15, banner.right - 14, banner.top + 45}, L"Refresh", theme::kBg, theme::kMuted, 19, 0, true);
            }
            content_y += 72.0f;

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
                    draw_text(se.detail, font_small_.ptr, {cr.left + 14, cr.top + 32, text_r, cr.top + 58}, theme::kMuted);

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
                        draw_btn({cr.right - 98, cr.top + 17, cr.right - 14, cr.top + 47}, L"Disable", theme::kBtnPrimary, theme::kText, 15, static_cast<int>(se.index), true);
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
                          font_small_.ptr, {banner.left + 14, banner.top + 30, banner.right - 130, banner.bottom - 6}, theme::kMuted);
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
                    draw_text(ap.full_name, font_small_.ptr, {cr.left + 14, cr.top + 28, cr.right - 220, cr.top + 50}, theme::kMuted);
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
                          font_small_.ptr, {banner.left + 14, banner.top + 30, banner.right - 130, banner.bottom - 6}, theme::kMuted);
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
                    draw_text(tk.folder, font_small_.ptr, {cr.left + 14, cr.top + 28, cr.right - 210, cr.top + 50}, theme::kMuted);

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
            D2D1_RECT_F banner{card_l, by, card_r, by + 64.0f};
            if (banner.bottom >= kTitleH && banner.top <= sz.height - bottom_bar_h) {
                fill_rrect(banner, 8.0f, theme::kAmberBg);
                draw_rrect(banner, 8.0f, theme::kAmber);
                draw_text(L"Troubleshooter & One-Click App / Windows Repair", font_title_.ptr,
                          {banner.left + 14, banner.top + 6, banner.right - 340, banner.top + 30}, theme::kAmber);
                draw_text(L"Something stopped working after tweaking? Run a targeted repair below, open Windows System Restore, or revert all tweaks.",
                          font_small_.ptr, {banner.left + 14, banner.top + 32, banner.right - 340, banner.bottom - 6}, theme::kMuted);
                draw_btn({banner.right - 326, banner.top + 16, banner.right - 166, banner.top + 46},
                         L"Open System Restore", theme::kCard, theme::kText, 44, 0, true);
                draw_btn({banner.right - 158, banner.top + 16, banner.right - 14, banner.top + 46},
                         L"Emergency Revert All", theme::kRedBg, theme::kRed, 6, 0, true);
            }
            content_y += 76.0f;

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
                    fill_rrect(rbox, 0.0f, theme::kBg);
                    draw_rrect(rbox, 0.0f, (repair_search_focused_ || !repair_query_.empty()) ? theme::kGreen : theme::kBorderStrong);
                    std::wstring rtxt = repair_query_.empty()
                        ? (repair_search_focused_ ? L"|" : L"Filter fixes...")
                        : (repair_query_ + (repair_search_focused_ ? L"|" : L""));
                    draw_text(rtxt, font_small_.ptr, {rbox.left + 8.0f, rbox.top + 6.0f, rbox.right - 24.0f, rbox.bottom - 4.0f},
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

            const float rcard_h = 98.0f;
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

                    fill_rrect(cr, 0.0f, rbg);
                    brush_->SetColor(theme::kTopHighlight);
                    rt_->DrawLine({cr.left + 1.0f, cr.top + 1.5f}, {cr.right - 1.0f, cr.top + 1.5f}, brush_.ptr, 1.0f);

                    float rw = logic::lerp_float(3.0f, 4.5f, rht);
                    brush_->SetColor(rrail);
                    rt_->FillRectangle({cr.left, cr.top, cr.left + rw, cr.bottom}, brush_.ptr);

                    if (is_running) {
                        float cw = cr.right - cr.left;
                        float scan_w = cw * 0.28f;
                        float phase = static_cast<float>(std::fmod(now_ms, 950.0)) / 950.0f;
                        float sl = cr.left + (cw + scan_w) * phase - scan_w;
                        float cl = std::max(cr.left, sl);
                        float crx = std::min(cr.right, sl + scan_w);
                        if (crx > cl) {
                            brush_->SetColor(D2D1::ColorF(theme::kAmber.r, theme::kAmber.g, theme::kAmber.b, 0.14f));
                            rt_->FillRectangle({cl, cr.top, crx, cr.bottom}, brush_.ptr);
                            brush_->SetColor(theme::kAmber);
                            rt_->FillRectangle({cl, cr.top, crx, cr.top + 2.5f}, brush_.ptr);
                        }
                    } else if (rsweep.active && rsweep.sweep_alpha > 0.01f) {
                        float cw = cr.right - cr.left;
                        float beam_w = cw * 0.30f;
                        float bl = cr.left + (cw + beam_w) * rsweep.sweep_pos - beam_w;
                        float cl = std::max(cr.left, bl);
                        float crx = std::min(cr.right, bl + beam_w);
                        if (crx > cl) {
                            brush_->SetColor(D2D1::ColorF(rglow.r, rglow.g, rglow.b, rsweep.sweep_alpha * 0.42f));
                            rt_->FillRectangle({cl, cr.top, crx, cr.bottom}, brush_.ptr);
                            brush_->SetColor(D2D1::ColorF(rglow.r, rglow.g, rglow.b, rsweep.sweep_alpha * 1.4f));
                            rt_->FillRectangle({cl, cr.top, crx, cr.top + 2.0f}, brush_.ptr);
                        }
                    }

                    brush_->SetColor(rborder);
                    rt_->DrawRectangle({cr.left + 0.5f, cr.top + 0.5f, cr.right - 0.5f, cr.bottom - 0.5f},
                                       brush_.ptr, (is_running || rsweep.active) ? 1.5f : 1.0f);
                    if (rht > 0.15f || rsweep.active) {
                        D2D1_COLOR_F bcol = rsweep.active ? rglow : rrail;
                        bcol.a = rsweep.active ? (0.35f + 0.65f * rsweep.border_alpha) : (rht * 0.85f);
                        draw_hud_brackets(cr, 7.0f, bcol, 1.5f);
                    }

                    draw_text(rp.title, font_title_.ptr, {cr.left + 18, cr.top + 8, cr.right - 234, cr.top + 34}, theme::kText);
                    draw_text(rp.symptom, font_small_.ptr, {cr.left + 18, cr.top + 34, cr.right - 234, cr.top + 62}, theme::kMuted);
                    draw_text(L"Fix: " + rp.fix_detail, font_small_.ptr, {cr.left + 18, cr.top + 64, cr.right - 234, cr.top + 92}, theme::kSubtleText);

                    if (is_fixed && !is_running) {
                        D2D1_RECT_F fb{cr.right - 222, cr.top + 33, cr.right - 120, cr.top + 57};
                        fill_rrect(fb, 0.0f, theme::kGreenBg);
                        draw_rrect(fb, 0.0f, theme::kGreen);
                        float chk_t = rsweep.active ? std::clamp(static_cast<float>((now_ms - repair_flash_start_ms_) / 360.0), 0.0f, 1.0f) : 1.0f;
                        draw_animated_checkmark({fb.left + 14.0f, (fb.top + fb.bottom) * 0.5f}, 10.0f, chk_t, theme::kGreen, 1.8f);
                        draw_text(L"FIXED", font_badge_.ptr, {fb.left + 18.0f, fb.top, fb.right - 4.0f, fb.bottom}, theme::kGreen);
                    } else if (rp.reboot_recommended) {
                        D2D1_RECT_F rb{cr.right - 222, cr.top + 33, cr.right - 120, cr.top + 57};
                        fill_rrect(rb, 0.0f, theme::kAmberBg);
                        draw_rrect(rb, 0.0f, theme::kAmber);
                        draw_text(L"Reboot Rec.", font_badge_.ptr, rb, theme::kAmber);
                    }
                    draw_btn({cr.right - 112, cr.top + 28, cr.right - 14, cr.top + 62},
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
            // 1. GPU Shader Cache & Crash-Dump Cleaner card
            float sy = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F sc_rc{card_l, sy, card_r, sy + 76.0f};
            if (sc_rc.bottom >= kTitleH && sc_rc.top <= sz.height - bottom_bar_h) {
                fill_rrect(sc_rc, 10.0f, theme::kCard);
                draw_rrect(sc_rc, 10.0f, theme::kBorder);
                draw_text(L"GPU Shader Cache & Crash-Dump Cleaner", font_title_.ptr,
                          {sc_rc.left + 16, sc_rc.top + 8, sc_rc.right - 220, sc_rc.top + 32}, theme::kText);
                std::wstring last_sc = engine_.last_shader_clean_summary();
                draw_text(last_sc.empty()
                              ? L"Wipes stale NVIDIA (DXCache/GLCache), AMD (DxCache/GLCache), DirectX D3DSCache, and Windows crash dumps."
                              : last_sc,
                          font_small_.ptr, {sc_rc.left + 16, sc_rc.top + 36, sc_rc.right - 220, sc_rc.bottom - 8},
                          last_sc.empty() ? theme::kMuted : theme::kGreen);
                draw_btn({sc_rc.right - 204, sc_rc.top + 21, sc_rc.right - 14, sc_rc.top + 55},
                         L"Clean Shader Cache & Dumps", theme::kBtnPrimary, theme::kText, 57, 0, true);
            }
            content_y += 86.0f;

            // 2. Live Ping & Jitter Monitor card
            float py = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F pm_rc{card_l, py, card_r, py + 114.0f};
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
                    draw_text(ptxt, font_small_.ptr, {pbox.left + 8, pbox.top + 6, pbox.right - 8, pbox.bottom - 4},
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
                draw_text(pline, font_small_.ptr, {pm_rc.left + 16, pm_rc.top + 78, pm_rc.right - 16, pm_rc.bottom - 8}, pcol);
            }
            content_y += 124.0f;

            // 3. Top Background RAM Inspector
            auto top_procs = engine_.snapshot_top_processes();
            float ry = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F rh_rc{card_l, ry, card_r, ry + 48.0f};
            if (rh_rc.bottom >= kTitleH && rh_rc.top <= sz.height - bottom_bar_h) {
                fill_rrect(rh_rc, 8.0f, theme::kCard);
                draw_rrect(rh_rc, 8.0f, theme::kBorder);
                draw_text(L"Top Background RAM Inspector (Vanguard & OS Protected)", font_body_.ptr,
                          {rh_rc.left + 14, rh_rc.top + 13, rh_rc.right - 150, rh_rc.bottom - 8}, theme::kText);
                draw_btn({rh_rc.right - 134, rh_rc.top + 9, rh_rc.right - 12, rh_rc.bottom - 9},
                         L"Refresh List", theme::kBtnPrimary, theme::kText, 61, 0, true);
            }
            content_y += 56.0f;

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
                        draw_text(proc.name, font_body_.ptr, {cr.left + 14, cr.top + 13, cr.right - 330, cr.bottom - 8}, theme::kText);
                        std::wstring info = std::to_wstring(proc.ram_mb) + L" MB  |  PID " + std::to_wstring(proc.pid) +
                                            (proc.priority_class == BELOW_NORMAL_PRIORITY_CLASS ? L"  |  Below Normal" : L"");
                        draw_text(info, font_small_.ptr, {cr.right - 322, cr.top + 14, cr.right - 190, cr.bottom - 8}, theme::kSubtleText);
                        draw_btn({cr.right - 182, cr.top + 9, cr.right - 88, cr.bottom - 9},
                                 L"Lower Prio", theme::kBg, theme::kSubtleText, 62, static_cast<int>(pi), true);
                        draw_btn({cr.right - 80, cr.top + 9, cr.right - 12, cr.bottom - 9},
                                 L"End", theme::kRedBg, theme::kRed, 63, static_cast<int>(pi), true);
                    }
                    content_y += 54.0f;
                }
            }
        }
    }
    // ==================== 3. PROFILES & BACKUPS (Hardware Status, Presets, JSON Profiles, Restore Points, Session Log) ====================
    else if (selected_nav_ == kNavProfiles) {
        auto sys = engine_.system_summary();
        int rec_total = 0, rec_done = 0;
        for (const auto& tv : items) {
            if (tv.is_optional) continue;
            ++rec_total;
            if (tv.state == TweakState::Applied || tv.state == TweakState::RebootNeeded) ++rec_done;
        }
        float ratio = logic::compute_progress_ratio(rec_done, rec_total);

        auto draw_section_card = [&](const wchar_t* title, const wchar_t* subtitle, D2D1_COLOR_F acc,
                                     const std::function<void(D2D1_RECT_F)>& body_fn, float h = 106.0f) {
            float y = kTitleH + content_y - snapped_scroll_y;
            D2D1_RECT_F cr{card_l, y, card_r, y + h};
            if (cr.bottom >= kTitleH && cr.top <= sz.height - bottom_bar_h) {
                fill_rrect(cr, 10.0f, theme::kCard);
                draw_rrect(cr, 10.0f, theme::kBorder);
                fill_rrect({cr.left + 1.5f, cr.top + 10.0f, cr.left + 5.0f, cr.bottom - 10.0f}, 2.0f, acc);
                draw_text(title, font_title_.ptr, {cr.left + 18, cr.top + 10, cr.right - 20, cr.top + 36}, theme::kText);
                draw_text(subtitle, font_small_.ptr, {cr.left + 18, cr.top + 36, cr.right - 20, cr.top + 56}, theme::kMuted);
                body_fn(cr);
            }
            content_y += h + 12.0f;
        };

        std::wstring hw_line = sys.hardware_profile_tag() + L"  -  " + sys.one_line();
        draw_section_card(
            L"Hardware-Aware Smart Preset & System Overview",
            hw_line.c_str(),
            theme::kText,
            [&](D2D1_RECT_F cr) {
                std::wstring plbl = L"Safe Gaming Optimization: " + std::to_wstring(rec_done) + L" / " +
                                    std::to_wstring(rec_total) + L" (" + std::to_wstring(static_cast<int>(ratio * 100.0f)) + L"%)";
                draw_text(plbl, font_small_.ptr, {cr.left + 18, cr.top + 60, cr.left + 324, cr.top + 82}, theme::kText);
                D2D1_RECT_F pbg{cr.left + 330, cr.top + 65, cr.right - 18, cr.top + 77};
                fill_rrect(pbg, 6.0f, theme::kBg);
                draw_rrect(pbg, 6.0f, theme::kBorder);
                target_safe_ratio_ = ratio;
                if (smooth_safe_ratio_ < 0.0f) smooth_safe_ratio_ = ratio;
                else if (std::fabs(smooth_safe_ratio_ - target_safe_ratio_) > 0.002f) request_anim_frame();
                float fw = (pbg.right - pbg.left) * std::clamp(smooth_safe_ratio_, 0.0f, 1.0f);
                bool safe_all_applied = (rec_total > 0 && rec_done == rec_total);
                if (fw > 2.0f) {
                    fill_rrect({pbg.left, pbg.top, pbg.left + fw, pbg.bottom}, 0.0f, theme::kGreen);
                    bool prog_gliding = (std::fabs(smooth_safe_ratio_ - target_safe_ratio_) > 0.004f) ||
                                        (now_ms >= batch_flash_start_ms_ && (now_ms - batch_flash_start_ms_) < 1300.0);
                    if (prog_gliding) {
                        float sw = std::min(64.0f, fw * 0.4f);
                        float ph = static_cast<float>(std::fmod(now_ms, 850.0)) / 850.0f;
                        float sl = pbg.left + (fw - sw) * ph;
                        fill_rrect({sl, pbg.top, sl + sw, pbg.bottom}, 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.38f));
                    }
                }
                draw_btn({cr.left + 18, cr.bottom - 38, cr.left + 196, cr.bottom - 8}, L"Balanced Gaming (Safest)",
                         theme::kGreenBg, theme::kGreen, 67, 0, true);
                draw_btn({cr.left + 204, cr.bottom - 38, cr.left + 372, cr.bottom - 8}, L"Competitive Preset",
                         safe_all_applied ? theme::kGreenBg : theme::kBtnPrimary,
                         safe_all_applied ? theme::kGreen : theme::kText, 5, 0, true);
                draw_btn({cr.left + 380, cr.bottom - 38, cr.left + 536, cr.bottom - 8}, L"Restore Stock Windows", theme::kBg, theme::kMuted, 6, 0, true);
                draw_btn({cr.left + 544, cr.bottom - 38, cr.left + 686, cr.bottom - 8}, L"Audit Changed (" + std::to_wstring(applied_all) + L")", theme::kCard, theme::kText, 22, 1, true);
            }, 132.0f);

        size_t drift_cnt = engine_.drifted_count();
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
            L"Tweak Drift Detector (Post-Windows-Update Recovery)",
            drift_sub.c_str(),
            drift_cnt > 0 ? theme::kAmber : theme::kGreen,
            [&](D2D1_RECT_F cr) {
                bool logon_on = engine_.auto_reapply_logon_enabled();
                draw_btn({cr.left + 18, cr.bottom - 38, cr.left + 196, cr.bottom - 8},
                         drift_cnt > 0 ? (L"Re-Apply Drifted (" + std::to_wstring(drift_cnt) + L")") : L"No Drift Detected",
                         drift_cnt > 0 ? theme::kAmberBg : theme::kGreenBg,
                         drift_cnt > 0 ? theme::kAmber : theme::kGreen, 46, 0, true);
                draw_btn({cr.left + 204, cr.bottom - 38, cr.left + 424, cr.bottom - 8},
                         logon_on ? L"Auto-Reapply at Logon: ON" : L"Auto-Reapply at Logon: OFF",
                         logon_on ? theme::kGreenBg : theme::kBg,
                         logon_on ? theme::kGreen : theme::kMuted, 64, 0, true);
                draw_btn({cr.left + 432, cr.bottom - 38, cr.left + 656, cr.bottom - 8},
                         auto_reapply_on_launch_ ? L"Auto-Reapply on Launch: ON" : L"Auto-Reapply on Launch: OFF",
                         auto_reapply_on_launch_ ? theme::kGreenBg : theme::kBg,
                         auto_reapply_on_launch_ ? theme::kGreen : theme::kMuted, 65, 0, true);
            }, 106.0f);

        draw_section_card(
            L"Accent Color Presets (Dark Slate Canvas)",
            L"Switch the active highlight accent across toggles, badges, progress bars, and active tabs.",
            theme::kGreen,
            [&](D2D1_RECT_F cr) {
                float ax = cr.left + 18.0f;
                for (int ai = 0; ai < 4; ++ai) {
                    bool sel = (accent_preset_ == ai);
                    draw_btn({ax, cr.bottom - 38, ax + 114, cr.bottom - 8},
                             theme::accent_preset_name(ai),
                             sel ? theme::kGreenBg : theme::kBg,
                             sel ? theme::kGreen : theme::kMuted, 55, ai, true);
                    ax += 122.0f;
                }
            }, 106.0f);

        draw_section_card(
            L"Custom Optimization Profiles (JSON)",
            L"Save your exact applied tweaks to a portable .json file or import a saved profile after a fresh Windows install.",
            theme::kBorderStrong,
            [&](D2D1_RECT_F cr) {
                draw_btn({cr.left + 18, cr.bottom - 38, cr.left + 168, cr.bottom - 8}, L"Export Profile...", theme::kBtnPrimary, theme::kText, 20, 0, true);
                draw_btn({cr.left + 178, cr.bottom - 38, cr.left + 328, cr.bottom - 8}, L"Import Profile...", theme::kBg, theme::kText, 21, 0, true);
            }, 106.0f);

        draw_section_card(
            L"System Restore & Rollback Snapshots",
            L"Snapshots are saved automatically to %ProgramData%\\FuckWindowsBai\\snapshots\\ before applying any tweak.",
            theme::kText,
            [&](D2D1_RECT_F cr) {
                draw_btn({cr.left + 18, cr.bottom - 38, cr.left + 206, cr.bottom - 8}, L"Create Restore Point", theme::kBtnPrimary, theme::kText, 4, 0, true);
                draw_btn({cr.left + 216, cr.bottom - 38, cr.left + 394, cr.bottom - 8}, L"Open System Restore", theme::kBg, theme::kText, 44, 0, true);
            }, 106.0f);

        draw_section_card(
            L"Persistent Session Action Log",
            L"Every registry write, service toggle, and API status code is written to %ProgramData%\\FuckWindowsBai\\logs\\session.log.",
            theme::kAmber,
            [&](D2D1_RECT_F cr) {
                auto lines = engine_.log_lines();
                std::wstring preview;
                size_t start = (lines.size() > 5) ? (lines.size() - 5) : 0;
                for (size_t i = start; i < lines.size(); ++i) preview += lines[i] + L"\n";
                if (preview.empty()) preview = L"No actions logged yet in this session.";
                draw_text(preview, font_small_.ptr, {cr.left + 18, cr.top + 60, cr.right - 18, cr.bottom - 44}, theme::kText);
                draw_btn({cr.left + 18, cr.bottom - 38, cr.left + 178, cr.bottom - 8}, L"Open Full Log", theme::kBg, theme::kText, 35, 0, true);
            }, 184.0f);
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
                  font_small_.ptr, {rb.left + 14, rb.top + 8, rb.right - 180, rb.bottom - 4}, theme::kAmber);
        draw_btn({rb.right - 166, rb.top + 4, rb.right - 44, rb.bottom - 4}, L"Restart PC Now", theme::kBg, theme::kAmber, 33, 0);
        draw_btn({rb.right - 36, rb.top + 4, rb.right - 10, rb.bottom - 4}, L"X", theme::kCard, theme::kMuted, 34, 0);
    }

    // Clickable Footer (opens Persistent Session Log Modal) + What's New
    std::wstring foot;
    if (busy_.load()) {
        std::lock_guard lock(ui_mtx_);
        foot = busy_text_;
    } else {
        foot = engine_.last_log();
    }

    float prog = update_progress_.load();
    D2D1_RECT_F foot_rc{14, sz.height - kFooterH + 8, sz.width - 216, sz.height - 4};
    draw_text(foot, font_small_.ptr, foot_rc, busy_.load() ? theme::kText : theme::kMuted);
    draw_btn({sz.width - 208, sz.height - kFooterH + 5, sz.width - 108, sz.height - 5}, L"What's New", theme::kCard, theme::kText, 36, 0);
    draw_btn({sz.width - 100, sz.height - kFooterH + 5, sz.width - 12, sz.height - 5}, L"Session Log", theme::kCard, theme::kMuted, 35, 0);
    hits_.push_back({foot_rc, 35, 0});

    // Expanding tactile click pulses on recently clicked action buttons
    for (const auto& cp : click_pulses_) {
        auto ps = logic::compute_click_pulse(now_ms - cp.start_ms, 260.0);
        if (!ps.active) continue;
        D2D1_RECT_F pr{cp.rect.left - ps.expand_px, cp.rect.top - ps.expand_px,
                       cp.rect.right + ps.expand_px, cp.rect.bottom + ps.expand_px};
        D2D1_COLOR_F pcol{cp.color.r, cp.color.g, cp.color.b, ps.alpha};
        brush_->SetColor(pcol);
        rt_->DrawRectangle({pr.left + 0.5f, pr.top + 0.5f, pr.right - 0.5f, pr.bottom - 0.5f}, brush_.ptr, 1.5f);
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
        fill_rrect({pill_rc.left + 3, pill_rc.top + 4, pill_rc.right + 3, pill_rc.bottom + 4}, 0.0f, D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.52f));
        fill_rrect(pill_rc, 0.0f, theme::hex(0x111722, 0.98f));
        draw_rrect(pill_rc, 0.0f, theme::kBorderStrong);
        draw_hud_brackets(pill_rc, 8.0f, theme::kGreen, 1.5f);

        float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(std::fmod(now_ms, 850.0)) * 0.00739f);
        brush_->SetColor(D2D1::ColorF(theme::kGreen.r, theme::kGreen.g, theme::kGreen.b, 0.40f + 0.60f * pulse));
        rt_->FillRectangle({pill_rc.left + 15.0f, pill_rc.top + 14.0f, pill_rc.left + 23.0f, pill_rc.top + 22.0f}, brush_.ptr);
        draw_text(foot, font_body_.ptr, {pill_rc.left + 32.0f, pill_rc.top + 8.0f, pill_rc.right - 14.0f, pill_rc.top + 30.0f}, theme::kText);

        D2D1_RECT_F trk{pill_rc.left + 14.0f, pill_rc.bottom - 10.0f, pill_rc.right - 14.0f, pill_rc.bottom - 5.0f};
        fill_rrect(trk, 0.0f, theme::kBg);
        float tw = trk.right - trk.left;
        float seg_w = tw * 0.30f;
        float phase = static_cast<float>(std::fmod(now_ms, 1100.0)) / 1100.0f;
        float seg_l = trk.left + (tw - seg_w) * (0.5f - 0.5f * std::cos(phase * 6.28318f));
        fill_rrect({seg_l, trk.top, seg_l + seg_w, trk.bottom}, 0.0f, theme::kGreen);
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

            fill_rrect({trc.left + 3, trc.top + 4, trc.right + 3, trc.bottom + 4}, 0.0f, D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.52f * ts.alpha));
            fill_rrect(trc, 0.0f, theme::hex(0x0E141F, 0.97f * ts.alpha));
            D2D1_COLOR_F acc_a{acc.r, acc.g, acc.b, ts.alpha};
            draw_rrect(trc, 0.0f, D2D1::ColorF(acc.r, acc.g, acc.b, 0.72f * ts.alpha));
            draw_hud_brackets(trc, 8.0f, acc_a, 1.5f);
            fill_rrect({trc.left, trc.top, trc.left + 3.5f, trc.bottom}, 0.0f, acc_a);

            D2D1_RECT_F badge{trc.left + 12.0f, trc.top + 14.0f, trc.left + 84.0f, trc.top + 36.0f};
            fill_rrect(badge, 0.0f, D2D1::ColorF(acc.r, acc.g, acc.b, 0.14f * ts.alpha));
            draw_rrect(badge, 0.0f, acc_a);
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
        fill_rrect(m, 0.0f, theme::kCard);
        draw_rrect(m, 0.0f, theme::kBorderStrong);
        draw_hud_brackets(m, 12.0f, theme::kGreen, 1.5f);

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
