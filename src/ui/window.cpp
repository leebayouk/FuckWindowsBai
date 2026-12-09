#include "ui/window.hpp"
#include "ui/theme.hpp"
#include "core/privilege.hpp"
#include "core/pure_logic.hpp"
#include "core/changelog.hpp"
#include "core/version.hpp"

#include <dwmapi.h>
#include <objbase.h>
#include <shobjidl.h>
#include <wincodec.h>
#include <windowsx.h>
#include <algorithm>
#include <cmath>
#include <cwctype>

namespace maxopt {

namespace {
constexpr UINT WM_APP_REFRESH = WM_APP + 1;
constexpr UINT WM_APP_EXIT_FOR_UPDATE = WM_APP + 2;
constexpr UINT WM_APP_TRAY = WM_APP + 3;

constexpr UINT kTrayCmdOpen = 3001;
constexpr UINT kTrayCmdPurge = 3002;
constexpr UINT kTrayCmdBooster = 3003;
constexpr UINT kTrayCmdAutoPurge = 3004;
constexpr UINT kTrayCmdExit = 3005;

constexpr DWORD kDwmUseImmersiveDarkMode = 20;
constexpr DWORD kDwmWindowCornerPreference = 33;
constexpr DWORD kDwmCornerRound = 2;

constexpr float kTitleH = 54.0f;
constexpr float kRailW  = 256.0f;
constexpr float kFooterH = 38.0f;
constexpr float kRebootH = 34.0f;
constexpr float kMinWinW = 1040.0f;
constexpr float kMinWinH = 620.0f;

constexpr int kNavCount    = 4;
constexpr int kNavPerf     = 0;
constexpr int kNavDebloat  = 1;
constexpr int kNavTools    = 2;
constexpr int kNavProfiles = 3;

const wchar_t* kNavLabels[kNavCount] = {
    L"Performance",
    L"Debloat",
    L"Live Tools",
    L"Profiles & Backups"
};

const wchar_t* kPerfSubLabels[4] = {
    L"CPU & Kernel",
    L"GPU & Input",
    L"Network",
    L"Memory & Storage"
};

const wchar_t* kDebloatSubLabels[4] = {
    L"MS Apps & Shell",
    L"Services & Tasks",
    L"Defender & Updates",
    L"Daily Apps"
};

const wchar_t* kToolsSubLabels[4] = {
    L"Startup Manager",
    L"AppX Browser",
    L"Task Manager",
    L"Troubleshooter"
};

const wchar_t* kFilterLabels[5] = {L"All", L"Changed", L"Default", L"Reboot", L"Optional"};

bool pt_in_rect(D2D1_POINT_2F p, const D2D1_RECT_F& r) {
    return p.x >= r.left && p.x <= r.right && p.y >= r.top && p.y <= r.bottom;
}

uint64_t make_hit_key(int kind, int param) {
    return (static_cast<uint64_t>(static_cast<uint32_t>(kind)) << 32) |
           static_cast<uint64_t>(static_cast<uint32_t>(param));
}

D2D1_COLOR_F lerp_color(D2D1_COLOR_F a, D2D1_COLOR_F b, float t) {
    return D2D1::ColorF(
        logic::lerp_float(a.r, b.r, t),
        logic::lerp_float(a.g, b.g, t),
        logic::lerp_float(a.b, b.b, t),
        logic::lerp_float(a.a, b.a, t));
}
} // namespace

MainWindow::MainWindow(OptimizerEngine& engine) : engine_(engine) {
    QueryPerformanceFrequency(&qpc_freq_);
    QueryPerformanceCounter(&last_qpc_);
    booster_thumb_ = engine_.game_booster_enabled() ? 1.0f : 0.0f;
    autopurge_thumb_ = engine_.auto_purge_enabled() ? 1.0f : 0.0f;
}

MainWindow::~MainWindow() {
    closing_.store(true);
    if (worker_.joinable()) worker_.join();
    remove_tray_icon();
    discard_device_resources();
}

bool MainWindow::init_d2d() {
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1),
                                 nullptr, reinterpret_cast<void**>(d2d_factory_.put())))) return false;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(dw_factory_.put())))) return false;

    auto mk_font = [&](float size, DWRITE_FONT_WEIGHT w, ComPtr<IDWriteTextFormat>& out) {
        return SUCCEEDED(dw_factory_->CreateTextFormat(
            L"Segoe UI", nullptr, w, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            size, L"en-us", out.put()));
    };
    if (!mk_font(15.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, font_title_)) return false;
    if (!mk_font(13.5f, DWRITE_FONT_WEIGHT_NORMAL, font_body_)) return false;
    if (!mk_font(12.4f, DWRITE_FONT_WEIGHT_NORMAL, font_small_)) return false;
    if (!mk_font(11.6f, DWRITE_FONT_WEIGHT_SEMI_BOLD, font_badge_)) return false;
    if (!mk_font(11.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD, font_section_)) return false;
    if (!mk_font(18.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, font_brand_)) return false;
    if (!mk_font(10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, font_group_)) return false;

    font_title_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    font_badge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    font_badge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    font_section_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    font_brand_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    font_brand_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    font_group_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    return true;
}

void MainWindow::discard_device_resources() {
    logo_bmp_.reset();
    brush_.reset();
    if (rt_) rt_->SetTarget(nullptr);
    backbuffer_bmp_.reset();
    swap_chain_.reset();
    rt_.reset();
    d2d_device_.reset();
    d3d_device_.reset();
}

void MainWindow::load_logo_bitmap() {
    if (!rt_ || !inst_) return;
    HRSRC res = FindResourceW(inst_, MAKEINTRESOURCEW(IDR_APP_LOGO), RT_RCDATA);
    if (!res) return;
    DWORD sz = SizeofResource(inst_, res);
    HGLOBAL mem = LoadResource(inst_, res);
    if (!mem || sz == 0) return;
    void* data = LockResource(mem);
    if (!data) return;

    ComPtr<IWICImagingFactory> wic;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(wic.put()))) || !wic) return;
    ComPtr<IWICStream> stream;
    if (FAILED(wic->CreateStream(stream.put())) || !stream) return;
    if (FAILED(stream->InitializeFromMemory(reinterpret_cast<BYTE*>(data), sz))) return;
    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(wic->CreateDecoderFromStream(stream.ptr, nullptr, WICDecodeMetadataCacheOnLoad,
                                            decoder.put())) || !decoder) return;
    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, frame.put())) || !frame) return;
    ComPtr<IWICFormatConverter> conv;
    if (FAILED(wic->CreateFormatConverter(conv.put())) || !conv) return;
    if (FAILED(conv->Initialize(frame.ptr, GUID_WICPixelFormat32bppPBGRA,
                                WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) return;
    rt_->CreateBitmapFromWicBitmap(conv.ptr, nullptr, logo_bmp_.put());
}

bool MainWindow::create_swapchain_bitmap() {
    if (!rt_ || !swap_chain_) return false;
    rt_->SetTarget(nullptr);
    backbuffer_bmp_.reset();

    ComPtr<IDXGISurface> surface;
    if (FAILED(swap_chain_->GetBuffer(0, __uuidof(IDXGISurface), reinterpret_cast<void**>(surface.put()))) || !surface) {
        return false;
    }

    D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
        static_cast<float>(dpi_), static_cast<float>(dpi_));
    if (FAILED(rt_->CreateBitmapFromDxgiSurface(surface.ptr, &props, backbuffer_bmp_.put())) || !backbuffer_bmp_) {
        return false;
    }
    rt_->SetTarget(backbuffer_bmp_.ptr);
    rt_->SetDpi(static_cast<float>(dpi_), static_cast<float>(dpi_));
    rt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    return true;
}

void MainWindow::resize_swapchain(UINT width, UINT height) {
    if (!rt_ || !swap_chain_ || width == 0 || height == 0) return;
    rt_->SetTarget(nullptr);
    backbuffer_bmp_.reset();
    HRESULT hr = swap_chain_->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0);
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
        discard_device_resources();
        return;
    }
    create_swapchain_bitmap();
}

bool MainWindow::ensure_render_target() {
    if (rt_ && swap_chain_ && backbuffer_bmp_ && brush_) return true;
    discard_device_resources();

    constexpr UINT kFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    static constexpr D3D_FEATURE_LEVEL kLevels[] = {
        D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0
    };
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, kFlags,
                                   kLevels, static_cast<UINT>(std::size(kLevels)), D3D11_SDK_VERSION,
                                   d3d_device_.put(), nullptr, nullptr);
    if (FAILED(hr)) {
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, kFlags,
                               kLevels, static_cast<UINT>(std::size(kLevels)), D3D11_SDK_VERSION,
                               d3d_device_.put(), nullptr, nullptr);
    }
    if (FAILED(hr) || !d3d_device_) return false;

    ComPtr<IDXGIDevice1> dxgi_dev;
    if (FAILED(d3d_device_->QueryInterface(__uuidof(IDXGIDevice1), reinterpret_cast<void**>(dxgi_dev.put()))) || !dxgi_dev) {
        discard_device_resources();
        return false;
    }
    dxgi_dev->SetMaximumFrameLatency(1);

    if (FAILED(d2d_factory_->CreateDevice(dxgi_dev.ptr, d2d_device_.put())) || !d2d_device_) {
        discard_device_resources();
        return false;
    }
    if (FAILED(d2d_device_->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, rt_.put())) || !rt_) {
        discard_device_resources();
        return false;
    }

    ComPtr<IDXGIAdapter> adapter;
    ComPtr<IDXGIFactory2> dxgi_factory;
    if (FAILED(dxgi_dev->GetAdapter(adapter.put())) || !adapter ||
        FAILED(adapter->GetParent(__uuidof(IDXGIFactory2), reinterpret_cast<void**>(dxgi_factory.put()))) || !dxgi_factory) {
        discard_device_resources();
        return false;
    }

    RECT rc{};
    GetClientRect(hwnd_, &rc);
    DXGI_SWAP_CHAIN_DESC1 scd{};
    scd.Width = std::max<UINT>(1, static_cast<UINT>(rc.right - rc.left));
    scd.Height = std::max<UINT>(1, static_cast<UINT>(rc.bottom - rc.top));
    scd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    scd.SampleDesc.Count = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.BufferCount = 2;
    scd.Scaling = DXGI_SCALING_STRETCH;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    scd.AlphaMode = DXGI_ALPHA_MODE_IGNORE;

    if (FAILED(dxgi_factory->CreateSwapChainForHwnd(d3d_device_.ptr, hwnd_, &scd, nullptr, nullptr, swap_chain_.put())) || !swap_chain_) {
        discard_device_resources();
        return false;
    }
    dxgi_factory->MakeWindowAssociation(hwnd_, DXGI_MWA_NO_ALT_ENTER);

    if (!create_swapchain_bitmap()) {
        discard_device_resources();
        return false;
    }
    if (FAILED(rt_->CreateSolidColorBrush(theme::kText, brush_.put())) || !brush_) {
        discard_device_resources();
        return false;
    }
    load_logo_bitmap();
    return true;
}

void MainWindow::setup_tray_icon() {
    if (tray_added_ || !hwnd_) return;
    nid_ = {};
    nid_.cbSize = sizeof(nid_);
    nid_.hWnd = hwnd_;
    nid_.uID = 1;
    nid_.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid_.uCallbackMessage = WM_APP_TRAY;
    nid_.hIcon = tray_hicon_;
    wcsncpy_s(nid_.szTip, L"FuckWindowsBai - Max Gaming Optimizer", _TRUNCATE);
    if (Shell_NotifyIconW(NIM_ADD, &nid_)) {
        tray_added_ = true;
    }
}

void MainWindow::remove_tray_icon() {
    if (tray_added_) {
        Shell_NotifyIconW(NIM_DELETE, &nid_);
        tray_added_ = false;
    }
}

void MainWindow::show_tray_menu() {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu, MF_STRING, kTrayCmdOpen, L"Open FuckWindowsBai");
    AppendMenuW(menu, MF_STRING, kTrayCmdPurge, L"Purge Standby RAM Now");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (engine_.game_booster_enabled() ? MF_CHECKED : 0),
                kTrayCmdBooster, L"Live Game Booster");
    AppendMenuW(menu, MF_STRING | (engine_.auto_purge_enabled() ? MF_CHECKED : 0),
                kTrayCmdAutoPurge, L"Auto-Purge Standby (<2 GB)");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kTrayCmdExit, L"Exit");

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd_);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd_, nullptr);
    DestroyMenu(menu);
}

std::wstring MainWindow::pick_profile_file(bool save_dialog) {
    COMDLG_FILTERSPEC filters[1] = {{L"FuckWindowsBai Profile (*.json)", L"*.json"}};
    if (save_dialog) {
        ComPtr<IFileSaveDialog> dlg;
        if (FAILED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(dlg.put()))) || !dlg) {
            return {};
        }
        dlg->SetFileTypes(1, filters);
        dlg->SetDefaultExtension(L"json");
        dlg->SetFileName(L"FuckWindowsBai-profile.json");
        if (FAILED(dlg->Show(hwnd_))) return {};
        ComPtr<IShellItem> item;
        if (FAILED(dlg->GetResult(item.put())) || !item) return {};
        PWSTR p = nullptr;
        if (FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &p)) || !p) return {};
        std::wstring out(p);
        CoTaskMemFree(p);
        return out;
    } else {
        ComPtr<IFileOpenDialog> dlg;
        if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(dlg.put()))) || !dlg) {
            return {};
        }
        dlg->SetFileTypes(1, filters);
        if (FAILED(dlg->Show(hwnd_))) return {};
        ComPtr<IShellItem> item;
        if (FAILED(dlg->GetResult(item.put())) || !item) return {};
        PWSTR p = nullptr;
        if (FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &p)) || !p) return {};
        std::wstring out(p);
        CoTaskMemFree(p);
        return out;
    }
}

void MainWindow::restart_pc_now() {
    enable_privilege(SE_SHUTDOWN_NAME);
    if (!InitiateSystemShutdownExW(nullptr, const_cast<LPWSTR>(L"FuckWindowsBai applying reboot-required optimizations"),
                                   3, FALSE, TRUE, SHTDN_REASON_MAJOR_APPLICATION | SHTDN_REASON_MINOR_RECONFIG)) {
        std::wstring cmd = L"shutdown.exe /r /t 3";
        STARTUPINFOW si{sizeof(si)};
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        PROCESS_INFORMATION pi{};
        if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
    }
}

void MainWindow::check_first_run_whats_new() {
    constexpr wchar_t kPrefKey[] = L"Software\\FuckWindowsBai";
    constexpr wchar_t kPrefVal[] = L"LastSeenWhatsNewVersion";
    auto seen = reg::read_string(HKEY_CURRENT_USER, kPrefKey, kPrefVal);
    if (!seen.has_value() || *seen != kAppVersion) {
        whats_new_modal_open_ = true; modal_anim_ = 0.0f; request_anim_frame();
        reg::write_string(HKEY_CURRENT_USER, kPrefKey, kPrefVal, kAppVersion);
    }
}

bool MainWindow::create(HINSTANCE inst) {
    inst_ = inst;
    if (!init_d2d()) return false;

    int cx_big = GetSystemMetrics(SM_CXICON);
    int cy_big = GetSystemMetrics(SM_CYICON);
    int cx_sm  = GetSystemMetrics(SM_CXSMICON);
    int cy_sm  = GetSystemMetrics(SM_CYSMICON);
    HICON icon_big = static_cast<HICON>(LoadImageW(inst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, cx_big, cy_big, LR_DEFAULTCOLOR));
    HICON icon_sm  = static_cast<HICON>(LoadImageW(inst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, cx_sm, cy_sm, LR_DEFAULTCOLOR));
    tray_hicon_ = icon_sm ? icon_sm : icon_big;

    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = inst;
    wc.hIcon = icon_big;
    wc.hIconSm = icon_sm;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"FuckWindowsBaiMainWindow";
    RegisterClassExW(&wc);

    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int w = std::min<int>(1280, static_cast<int>((work.right - work.left) * 0.94));
    int h = std::min<int>(800, static_cast<int>((work.bottom - work.top) * 0.92));
    int x = work.left + ((work.right - work.left) - w) / 2;
    int y = work.top + ((work.bottom - work.top) - h) / 2;

    hwnd_ = CreateWindowExW(
        0, wc.lpszClassName, L"FuckWindowsBai - Max Windows Gaming Optimizer",
        WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX,
        x, y, w, h, nullptr, nullptr, inst, this);
    if (!hwnd_) return false;

    if (icon_big) SendMessageW(hwnd_, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon_big));
    if (icon_sm)  SendMessageW(hwnd_, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon_sm));

    dpi_ = GetDpiForWindow(hwnd_);
    int scaled_w = std::min<int>(to_px(1280.0f), static_cast<int>((work.right - work.left) * 0.95));
    int scaled_h = std::min<int>(to_px(800.0f), static_cast<int>((work.bottom - work.top) * 0.93));
    int sx = work.left + ((work.right - work.left) - scaled_w) / 2;
    int sy = work.top + ((work.bottom - work.top) - scaled_h) / 2;
    SetWindowPos(hwnd_, nullptr, sx, sy, scaled_w, scaled_h, SWP_NOZORDER | SWP_NOACTIVATE);

    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd_, kDwmUseImmersiveDarkMode, &dark, sizeof(dark));
    DWORD corner = kDwmCornerRound;
    DwmSetWindowAttribute(hwnd_, kDwmWindowCornerPreference, &corner, sizeof(corner));

    setup_tray_icon();
    check_first_run_whats_new();
    ShowWindow(hwnd_, SW_SHOW);
    UpdateWindow(hwnd_);

    run_async(L"Inspecting system state & checking updates...", [this] {
        engine_.inspect_all();
        auto info = AutoUpdater::check_latest();
        {
            std::lock_guard lock(ui_mtx_);
            update_info_ = info;
        }
        if (info.available) {
            engine_.set_log(info.status + L" - Click the Update button in the top bar to install.");
        }
    }, false, -1);
    return true;
}

double MainWindow::qpc_now_ms() const {
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    if (qpc_freq_.QuadPart <= 0) return 0.0;
    return static_cast<double>(now.QuadPart) * 1000.0 / static_cast<double>(qpc_freq_.QuadPart);
}

void MainWindow::request_anim_frame() {
    if (!anim_running_) {
        QueryPerformanceCounter(&last_qpc_);
        anim_running_ = true;
    }
}

void MainWindow::reset_scroll_immediate() {
    scroll_y_ = 0.0f;
    target_scroll_y_ = 0.0f;
}

bool MainWindow::step_animations(float dt_sec) {
    bool active = false;

    // Smooth main & modal scrolling
    target_scroll_y_ = std::clamp(target_scroll_y_, 0.0f, std::max(0.0f, max_scroll_));
    scroll_y_ = logic::exp_smooth(scroll_y_, target_scroll_y_, 22.0f, dt_sec, 0.25f);
    if (std::fabs(scroll_y_ - target_scroll_y_) > 0.25f) active = true;

    modal_target_scroll_y_ = std::clamp(modal_target_scroll_y_, 0.0f, std::max(0.0f, modal_max_scroll_));
    modal_scroll_y_ = logic::exp_smooth(modal_scroll_y_, modal_target_scroll_y_, 22.0f, dt_sec, 0.25f);
    if (std::fabs(modal_scroll_y_ - modal_target_scroll_y_) > 0.25f) active = true;

    // Smooth active left-rail bar slide
    float target_nav_y = 190.0f + static_cast<float>(selected_nav_) * 48.0f + 8.0f;
    if (nav_indicator_y_ < 0.0f) {
        nav_indicator_y_ = target_nav_y;
    } else {
        nav_indicator_y_ = logic::exp_smooth(nav_indicator_y_, target_nav_y, 24.0f, dt_sec, 0.2f);
        if (std::fabs(nav_indicator_y_ - target_nav_y) > 0.2f) active = true;
    }

    // Smooth sub-tab underline slide
    if (target_sub_l_ >= 0.0f && target_sub_r_ > target_sub_l_) {
        if (sub_underline_l_ < 0.0f) {
            sub_underline_l_ = target_sub_l_;
            sub_underline_r_ = target_sub_r_;
        } else {
            sub_underline_l_ = logic::exp_smooth(sub_underline_l_, target_sub_l_, 24.0f, dt_sec, 0.25f);
            sub_underline_r_ = logic::exp_smooth(sub_underline_r_, target_sub_r_, 24.0f, dt_sec, 0.25f);
            if (std::fabs(sub_underline_l_ - target_sub_l_) > 0.25f ||
                std::fabs(sub_underline_r_ - target_sub_r_) > 0.25f) {
                active = true;
            }
        }
    }

    // Smooth modal fade & scale-in
    bool any_modal_now = (info_modal_idx_ >= 0 || confirm_modal_idx_ >= 0 || about_modal_open_ || log_modal_open_ || whats_new_modal_open_);
    if (any_modal_now) {
        modal_anim_ = logic::exp_smooth(modal_anim_, 1.0f, 24.0f, dt_sec, 0.01f);
        if (std::fabs(modal_anim_ - 1.0f) > 0.01f) active = true;
    } else {
        modal_anim_ = 0.0f;
    }

    // Smooth sidebar toggle switch thumbs
    float target_b = engine_.game_booster_enabled() ? 1.0f : 0.0f;
    float target_ap = engine_.auto_purge_enabled() ? 1.0f : 0.0f;
    booster_thumb_ = logic::exp_smooth(booster_thumb_, target_b, 26.0f, dt_sec, 0.01f);
    autopurge_thumb_ = logic::exp_smooth(autopurge_thumb_, target_ap, 26.0f, dt_sec, 0.01f);
    if (std::fabs(booster_thumb_ - target_b) > 0.01f || std::fabs(autopurge_thumb_ - target_ap) > 0.01f) {
        active = true;
    }

    // Timed effects (toast, card flash, busy spinner, update progress)
    double now_ms = qpc_now_ms();
    bool toast_live = (!toast_text_.empty() && now_ms >= toast_start_ms_ && (now_ms - toast_start_ms_) < 4500.0);
    if (!toast_live && !toast_text_.empty()) toast_text_.clear();
    bool flash_live = (flash_tweak_idx_ >= 0 && now_ms >= flash_start_ms_ && (now_ms - flash_start_ms_) < 1200.0);
    if (!flash_live && flash_tweak_idx_ >= 0) flash_tweak_idx_ = -1;

    // Smooth hover color fades for buttons and tweak cards
    if (hovered_hit_key_ != 0 && hover_alphas_.find(hovered_hit_key_) == hover_alphas_.end()) {
        hover_alphas_[hovered_hit_key_] = 0.0f;
    }
    for (auto it = hover_alphas_.begin(); it != hover_alphas_.end(); ) {
        float target = (it->first == hovered_hit_key_) ? 1.0f : 0.0f;
        it->second = logic::exp_smooth(it->second, target, 18.0f, dt_sec, 0.01f);
        if (std::fabs(it->second - target) > 0.01f) {
            active = true;
            ++it;
        } else if (target == 0.0f) {
            it = hover_alphas_.erase(it);
        } else {
            ++it;
        }
    }

    if (hovered_card_idx_ >= 0 && card_hover_alphas_.find(hovered_card_idx_) == card_hover_alphas_.end()) {
        card_hover_alphas_[hovered_card_idx_] = 0.0f;
    }
    for (auto it = card_hover_alphas_.begin(); it != card_hover_alphas_.end(); ) {
        float target = (it->first == hovered_card_idx_) ? 1.0f : 0.0f;
        it->second = logic::exp_smooth(it->second, target, 16.0f, dt_sec, 0.01f);
        if (std::fabs(it->second - target) > 0.01f) {
            active = true;
            ++it;
        } else if (target == 0.0f) {
            it = card_hover_alphas_.erase(it);
        } else {
            ++it;
        }
    }

    if (busy_.load() || update_progress_.load() >= 0.0f || toast_live || flash_live) {
        active = true;
    }
    return active;
}

int MainWindow::run() {
    MSG msg{};
    while (true) {
        if (anim_running_ && hwnd_ && IsWindowVisible(hwnd_) && !IsIconic(hwnd_)) {
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) return static_cast<int>(msg.wParam);
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            if (closing_.load()) break;
            LARGE_INTEGER now{};
            QueryPerformanceCounter(&now);
            float dt = (qpc_freq_.QuadPart > 0)
                ? static_cast<float>(now.QuadPart - last_qpc_.QuadPart) / static_cast<float>(qpc_freq_.QuadPart)
                : 0.016f;
            last_qpc_ = now;
            anim_running_ = step_animations(dt);
            render(); // Presents with DXGI VSync (Present(1, 0))
        } else {
            BOOL ret = GetMessageW(&msg, nullptr, 0, 0);
            if (ret <= 0) break;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    return static_cast<int>(msg.wParam);
}

void MainWindow::show_toast(const std::wstring& msg, int kind) {
    if (msg.empty()) return;
    toast_text_ = msg;
    toast_kind_ = kind;
    toast_start_ms_ = qpc_now_ms();
    request_anim_frame();
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::run_async(std::wstring busy_label, std::function<void()> fn, bool show_toast_on_done, int target_tweak_idx) {
    if (closing_.load() || busy_.exchange(true)) return;
    if (worker_.joinable()) worker_.join();
    {
        std::lock_guard lock(ui_mtx_);
        busy_text_ = std::move(busy_label);
    }
    pending_toast_on_done_ = show_toast_on_done;
    pending_flash_idx_ = target_tweak_idx;
    active_tweak_idx_.store(target_tweak_idx);
    request_anim_frame();
    InvalidateRect(hwnd_, nullptr, FALSE);

    worker_ = std::thread([this, task = std::move(fn)] {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        task();
        CoUninitialize();
        active_tweak_idx_.store(-1);
        busy_.store(false);
        if (!closing_.load() && hwnd_) {
            PostMessageW(hwnd_, WM_APP_REFRESH, 1, 0);
        }
    });
}

void MainWindow::trigger_update_check(bool silent) {
    run_async(L"Checking GitHub releases...", [this, silent] {
        auto info = AutoUpdater::check_latest();
        {
            std::lock_guard lock(ui_mtx_);
            update_info_ = info;
        }
        if (!silent || info.available) {
            engine_.set_log(info.status);
        }
    }, !silent, -1);
}

void MainWindow::trigger_update_install() {
    std::wstring url;
    {
        std::lock_guard lock(ui_mtx_);
        url = update_info_.download_url;
    }
    if (url.empty()) {
        trigger_update_check(false);
        return;
    }
    run_async(L"Starting update download...", [this, url] {
        update_progress_.store(0.01f);
        std::wstring err;
        bool ok = AutoUpdater::download_and_launch_installer(
            url,
            [this](float pct, const std::wstring& msg) {
                update_progress_.store(pct);
                {
                    std::lock_guard lock(ui_mtx_);
                    busy_text_ = msg;
                }
                if (!closing_.load() && hwnd_) {
                    PostMessageW(hwnd_, WM_APP_REFRESH, 0, 0);
                }
            },
            err);
        if (ok) {
            if (!closing_.load() && hwnd_) {
                PostMessageW(hwnd_, WM_APP_EXIT_FOR_UPDATE, 0, 0);
            }
        } else {
            update_progress_.store(-1.0f);
            engine_.set_log(L"Update failed: " + err);
        }
    });
}

void MainWindow::switch_main_nav(int nav_idx) {
    if (nav_idx < 0 || nav_idx >= kNavCount) return;
    selected_nav_ = nav_idx;
    focused_tweak_idx_ = -1;
    reset_scroll_immediate();
    sub_underline_l_ = -1.0f;
    sub_underline_r_ = -1.0f;
    search_focused_ = false;
    search_query_.clear();
    filter_mode_ = 0;
    request_anim_frame();
    InvalidateRect(hwnd_, nullptr, FALSE);
    if (selected_nav_ == kNavTools) {
        if (tools_sub_ == 1 && engine_.snapshot_appx().empty() && !busy_.load()) {
            run_async(L"Scanning installed AppX packages...", [this] { engine_.scan_appx(); });
        } else if (tools_sub_ == 2 && engine_.snapshot_tasks().empty() && !busy_.load()) {
            run_async(L"Scanning scheduled tasks...", [this] { engine_.scan_tasks(); });
        }
    }
}

void MainWindow::switch_sub_tab(int sub_idx) {
    focused_tweak_idx_ = -1;
    reset_scroll_immediate();
    request_anim_frame();
    if (selected_nav_ == kNavPerf && sub_idx >= 0 && sub_idx < 4) {
        perf_sub_ = sub_idx;
    } else if (selected_nav_ == kNavDebloat && sub_idx >= 0 && sub_idx < 4) {
        debloat_sub_ = sub_idx;
    } else if (selected_nav_ == kNavTools && sub_idx >= 0 && sub_idx < 4) {
        tools_sub_ = sub_idx;
        if (tools_sub_ == 1 && engine_.snapshot_appx().empty() && !busy_.load()) {
            run_async(L"Scanning installed AppX packages...", [this] { engine_.scan_appx(); });
        } else if (tools_sub_ == 2 && engine_.snapshot_tasks().empty() && !busy_.load()) {
            run_async(L"Scanning scheduled tasks...", [this] { engine_.scan_tasks(); });
        }
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

LRESULT CALLBACK MainWindow::wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    MainWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<MainWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->handle_msg(msg, wp, lp);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT MainWindow::handle_msg(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_NCCALCSIZE:
            return 0;

        case WM_ERASEBKGND:
            return 1;

        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
            mmi->ptMinTrackSize.x = to_px(kMinWinW);
            mmi->ptMinTrackSize.y = to_px(kMinWinH);
            return 0;
        }

        case WM_APP_TRAY:
            if (lp == WM_LBUTTONUP || lp == WM_LBUTTONDBLCLK) {
                ShowWindow(hwnd_, SW_SHOW);
                ShowWindow(hwnd_, SW_RESTORE);
                SetForegroundWindow(hwnd_);
            } else if (lp == WM_RBUTTONUP) {
                show_tray_menu();
            }
            return 0;

        case WM_COMMAND:
            switch (LOWORD(wp)) {
                case kTrayCmdOpen:
                    ShowWindow(hwnd_, SW_SHOW);
                    ShowWindow(hwnd_, SW_RESTORE);
                    SetForegroundWindow(hwnd_);
                    return 0;
                case kTrayCmdPurge:
                    run_async(L"Purging standby RAM...", [this] { engine_.quick_standby_purge(); });
                    return 0;
                case kTrayCmdBooster:
                    engine_.set_game_booster(!engine_.game_booster_enabled());
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                case kTrayCmdAutoPurge:
                    engine_.set_auto_purge(!engine_.auto_purge_enabled());
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                case kTrayCmdExit:
                    DestroyWindow(hwnd_);
                    return 0;
            }
            return 0;

        case WM_NCHITTEST: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            RECT wr{};
            GetWindowRect(hwnd_, &wr);
            const int b = 6;
            bool left = pt.x < wr.left + b;
            bool right = pt.x >= wr.right - b;
            bool top = pt.y < wr.top + b;
            bool bottom = pt.y >= wr.bottom - b;
            if (top && left) return HTTOPLEFT;
            if (top && right) return HTTOPRIGHT;
            if (bottom && left) return HTBOTTOMLEFT;
            if (bottom && right) return HTBOTTOMRIGHT;
            if (left) return HTLEFT;
            if (right) return HTRIGHT;
            if (top) return HTTOP;
            if (bottom) return HTBOTTOM;

            POINT cli = pt;
            ScreenToClient(hwnd_, &cli);
            D2D1_POINT_2F dip{to_dip(cli.x), to_dip(cli.y)};
            if (dip.y < kTitleH && dip.x >= kRailW) {
                for (const auto& h : hits_) {
                    if (pt_in_rect(dip, h.rect)) return HTCLIENT;
                }
                return HTCAPTION;
            }
            return HTCLIENT;
        }

        case WM_DPICHANGED: {
            dpi_ = HIWORD(wp);
            if (rt_) {
                rt_->SetDpi(static_cast<float>(dpi_), static_cast<float>(dpi_));
                create_swapchain_bitmap();
            }
            auto* nr = reinterpret_cast<RECT*>(lp);
            SetWindowPos(hwnd_, nullptr, nr->left, nr->top, nr->right - nr->left, nr->bottom - nr->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        case WM_SIZE:
            if (LOWORD(lp) > 0 && HIWORD(lp) > 0) {
                resize_swapchain(LOWORD(lp), HIWORD(lp));
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;

        case WM_KEYDOWN: {
            if (update_progress_.load() >= 0.0f) return 0;
            const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            const bool any_modal = (info_modal_idx_ >= 0 || confirm_modal_idx_ >= 0 || about_modal_open_ || log_modal_open_ || whats_new_modal_open_);
            if (wp == VK_ESCAPE) {
                if (any_modal) {
                    info_modal_idx_ = -1;
                    confirm_modal_idx_ = -1;
                    about_modal_open_ = false;
                    log_modal_open_ = false;
                    whats_new_modal_open_ = false;
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (search_focused_ || !search_query_.empty() || filter_mode_ != 0) {
                    search_focused_ = false;
                    search_query_.clear();
                    filter_mode_ = 0;
                    reset_scroll_immediate();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
            }
            if (ctrl && !any_modal) {
                if (wp == 'F') {
                    search_focused_ = true;
                    reset_scroll_immediate();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                int nav_idx = logic::map_ctrl_digit_to_nav(static_cast<unsigned int>(wp), kNavCount);
                if (nav_idx >= 0) {
                    switch_main_nav(nav_idx);
                    return 0;
                }
            }
            if (!ctrl && !any_modal && !visible_tweak_indices_.empty()) {
                if (wp == VK_DOWN || wp == VK_UP) {
                    int delta = (wp == VK_DOWN) ? 1 : -1;
                    focused_tweak_idx_ = logic::step_list_selection(visible_tweak_indices_, focused_tweak_idx_, delta);
                    for (size_t pos = 0; pos < visible_tweak_indices_.size(); ++pos) {
                        if (visible_tweak_indices_[pos] == focused_tweak_idx_) {
                            float desired_y = static_cast<float>(pos) * 122.0f;
                            if (desired_y < target_scroll_y_) target_scroll_y_ = desired_y;
                            else if (desired_y > target_scroll_y_ + 360.0f) target_scroll_y_ = std::min(max_scroll_, desired_y - 240.0f);
                            break;
                        }
                    }
                    request_anim_frame();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (wp == VK_RETURN && focused_tweak_idx_ >= 0 && !busy_.load()) {
                    int idx = focused_tweak_idx_;
                    auto views = engine_.snapshot_views();
                    if (static_cast<size_t>(idx) < views.size() && views[static_cast<size_t>(idx)].is_optional) {
                        confirm_modal_idx_ = idx;
                        modal_anim_ = 0.0f;
                        request_anim_frame();
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        return 0;
                    }
                    run_async(L"Applying tweak...", [this, idx] {
                        auto r = engine_.apply_one(static_cast<size_t>(idx));
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    }, true, idx);
                    return 0;
                }
                if (wp == VK_SPACE && !search_focused_ && focused_tweak_idx_ >= 0) {
                    info_modal_idx_ = focused_tweak_idx_;
                    modal_scroll_y_ = 0.0f;
                    modal_target_scroll_y_ = 0.0f;
                    modal_max_scroll_ = 0.0f;
                    modal_anim_ = 0.0f;
                    request_anim_frame();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
            }
            return 0;
        }

        case WM_CHAR:
            if (update_progress_.load() >= 0.0f) return 0;
            if (search_focused_ && info_modal_idx_ < 0 && confirm_modal_idx_ < 0 && !about_modal_open_ && !log_modal_open_ && !whats_new_modal_open_) {
                wchar_t ch = static_cast<wchar_t>(wp);
                if (ch == L'\b') {
                    if (!search_query_.empty()) search_query_.pop_back();
                } else if (ch >= 32 && ch < 127 && search_query_.size() < 40) {
                    search_query_.push_back(ch);
                }
                reset_scroll_immediate();
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;

        case WM_MOUSEMOVE:
            if (!tracking_mouse_) {
                TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd_, 0};
                TrackMouseEvent(&tme);
                tracking_mouse_ = true;
            }
            mouse_dip_ = {to_dip(GET_X_LPARAM(lp)), to_dip(GET_Y_LPARAM(lp))};
            request_anim_frame();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;

        case WM_MOUSELEAVE:
            tracking_mouse_ = false;
            mouse_dip_ = {-1.0f, -1.0f};
            hovered_hit_key_ = 0;
            hovered_card_idx_ = -1;
            request_anim_frame();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;

        case WM_MOUSEWHEEL: {
            if (update_progress_.load() >= 0.0f) return 0;
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            if (info_modal_idx_ >= 0) {
                modal_target_scroll_y_ = logic::clamp_modal_scroll(modal_target_scroll_y_, static_cast<float>(delta) / 120.0f, 52.0f, modal_max_scroll_, 0.0f);
                request_anim_frame();
                return 0;
            }
            if (confirm_modal_idx_ >= 0 || about_modal_open_ || log_modal_open_ || whats_new_modal_open_) return 0;
            target_scroll_y_ = logic::clamp_scroll(target_scroll_y_, static_cast<float>(delta) / 120.0f, 64.0f, max_scroll_);
            request_anim_frame();
            return 0;
        }

        case WM_LBUTTONUP: {
            if (update_progress_.load() >= 0.0f) return 0;
            D2D1_POINT_2F p{to_dip(GET_X_LPARAM(lp)), to_dip(GET_Y_LPARAM(lp))};
            if (info_modal_idx_ >= 0 || confirm_modal_idx_ >= 0 || about_modal_open_ || log_modal_open_ || whats_new_modal_open_) {
                for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
                    const auto& h = *it;
                    if (!pt_in_rect(p, h.rect)) continue;
                    if (h.kind == 12) {
                        info_modal_idx_ = -1;
                        confirm_modal_idx_ = -1;
                        about_modal_open_ = false;
                        log_modal_open_ = false;
                        whats_new_modal_open_ = false;
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        return 0;
                    }
                    if (h.kind == 13 && !busy_.load()) {
                        int idx = confirm_modal_idx_;
                        confirm_modal_idx_ = -1;
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        run_async(L"Creating restore point & applying advanced tweak...", [this, idx] {
                            engine_.create_snapshot();
                            auto r = engine_.apply_one(static_cast<size_t>(idx));
                            if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                        }, true, idx);
                        return 0;
                    }
                    if (h.kind == 14 && !busy_.load()) {
                        int idx = confirm_modal_idx_;
                        confirm_modal_idx_ = -1;
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        run_async(L"Applying advanced tweak...", [this, idx] {
                            auto r = engine_.apply_one(static_cast<size_t>(idx));
                            if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                        }, true, idx);
                        return 0;
                    }
                    if (h.kind == 37 && !busy_.load() && info_modal_idx_ >= 0) {
                        int idx = info_modal_idx_;
                        info_modal_idx_ = -1;
                        modal_scroll_y_ = 0.0f; modal_target_scroll_y_ = 0.0f;
                        auto views = engine_.snapshot_views();
                        if (static_cast<size_t>(idx) < views.size() && views[static_cast<size_t>(idx)].is_optional) {
                            confirm_modal_idx_ = idx; modal_anim_ = 0.0f; request_anim_frame();
                            InvalidateRect(hwnd_, nullptr, FALSE);
                            return 0;
                        }
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        run_async(L"Applying tweak...", [this, idx] {
                            auto r = engine_.apply_one(static_cast<size_t>(idx));
                            if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                        }, true, idx);
                        return 0;
                    }
                    if (h.kind == 38 && !busy_.load() && info_modal_idx_ >= 0) {
                        int idx = info_modal_idx_;
                        info_modal_idx_ = -1;
                        modal_scroll_y_ = 0.0f; modal_target_scroll_y_ = 0.0f;
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        run_async(L"Reverting tweak...", [this, idx] {
                            auto r = engine_.revert_one(static_cast<size_t>(idx));
                            if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                        }, true, idx);
                        return 0;
                    }
                }
                if (!pt_in_rect(p, modal_rect_)) {
                    info_modal_idx_ = -1;
                    confirm_modal_idx_ = -1;
                    about_modal_open_ = false;
                    log_modal_open_ = false;
                    whats_new_modal_open_ = false;
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
                return 0;
            }

            search_focused_ = false;
            for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
                const auto& h = *it;
                if (!pt_in_rect(p, h.rect)) continue;
                if (h.kind == 23) { search_focused_ = true; InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 24) { search_query_.clear(); filter_mode_ = 0; reset_scroll_immediate(); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 22) { filter_mode_ = h.param; reset_scroll_immediate(); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 7)  { ShowWindow(hwnd_, SW_MINIMIZE); return 0; }
                if (h.kind == 32) { ShowWindow(hwnd_, SW_HIDE); return 0; }
                if (h.kind == 8)  { DestroyWindow(hwnd_); return 0; }
                if (h.kind == 11) { about_modal_open_ = true; modal_anim_ = 0.0f; request_anim_frame(); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 35) { log_modal_open_ = true; modal_anim_ = 0.0f; request_anim_frame(); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 36) { whats_new_modal_open_ = true; modal_anim_ = 0.0f; request_anim_frame(); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 9)  { info_modal_idx_ = h.param; modal_anim_ = 0.0f; request_anim_frame(); modal_scroll_y_ = 0.0f; modal_target_scroll_y_ = 0.0f; modal_max_scroll_ = 0.0f; InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 34) { reboot_banner_visible_.store(false); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 33) { restart_pc_now(); return 0; }
                if (h.kind == 45) { toast_text_.clear(); request_anim_frame(); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 30) {
                    bool nv = !engine_.game_booster_enabled();
                    engine_.set_game_booster(nv);
                    show_toast(nv ? L"Game Booster enabled (watches competitive games)" : L"Game Booster disabled", nv ? 1 : 0);
                    return 0;
                }
                if (h.kind == 31) {
                    bool nv = !engine_.auto_purge_enabled();
                    engine_.set_auto_purge(nv);
                    show_toast(nv ? L"Auto-Purge Standby RAM enabled (<2 GB free)" : L"Auto-Purge Standby RAM disabled", nv ? 1 : 0);
                    return 0;
                }
                if (h.kind == 1)  { switch_main_nav(h.param); return 0; }
                if (h.kind == 48) { switch_main_nav(kNavProfiles); return 0; }
                if (h.kind == 39) { switch_sub_tab(h.param); return 0; }
                if (busy_.load()) return 0;

                if (h.kind == 2) {
                    int idx = h.param;
                    auto views = engine_.snapshot_views();
                    if (idx >= 0 && static_cast<size_t>(idx) < views.size() && views[static_cast<size_t>(idx)].is_optional) {
                        confirm_modal_idx_ = idx; modal_anim_ = 0.0f; request_anim_frame();
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        return 0;
                    }
                    run_async(L"Applying tweak...", [this, idx] {
                        auto r = engine_.apply_one(static_cast<size_t>(idx));
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    }, true, idx);
                } else if (h.kind == 3) {
                    int idx = h.param;
                    run_async(L"Reverting tweak...", [this, idx] {
                        auto r = engine_.revert_one(static_cast<size_t>(idx));
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    }, true, idx);
                } else if (h.kind == 4) {
                    run_async(L"Creating restore point & snapshot...", [this] { engine_.create_snapshot(); });
                } else if (h.kind == 5) {
                    run_async(L"Applying Vanguard-Safe Gaming preset...", [this] {
                        auto r = engine_.apply_all();
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    });
                } else if (h.kind == 6) {
                    run_async(L"Reverting all tweaks from snapshot...", [this] {
                        auto r = engine_.revert_all();
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    });
                } else if (h.kind == 40) {
                    Category cat = static_cast<Category>(h.param);
                    run_async(std::wstring(L"Applying ") + category_label(cat) + L"...", [this, cat] {
                        auto r = engine_.apply_category(cat);
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    });
                } else if (h.kind == 41) {
                    Category cat = static_cast<Category>(h.param);
                    run_async(std::wstring(L"Reverting ") + category_label(cat) + L"...", [this, cat] {
                        auto r = engine_.revert_category(cat);
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    });
                } else if (h.kind == 42) {
                    run_async(L"Purging standby RAM...", [this] { engine_.quick_standby_purge(); });
                } else if (h.kind == 10) {
                    bool avail = false;
                    {
                        std::lock_guard lock(ui_mtx_);
                        avail = update_info_.available;
                    }
                    if (avail) trigger_update_install();
                    else trigger_update_check(false);
                } else if (h.kind == 15) {
                    int idx = h.param;
                    run_async(L"Disabling startup item...", [this, idx] { engine_.toggle_startup(static_cast<size_t>(idx), false); });
                } else if (h.kind == 16) {
                    int idx = h.param;
                    run_async(L"Enabling startup item...", [this, idx] { engine_.toggle_startup(static_cast<size_t>(idx), true); });
                } else if (h.kind == 17) {
                    run_async(L"Disabling all safe startup items...", [this] { engine_.set_all_safe_startup(false); });
                } else if (h.kind == 18) {
                    run_async(L"Re-enabling all safe startup items...", [this] { engine_.set_all_safe_startup(true); });
                } else if (h.kind == 19) {
                    run_async(L"Scanning startup apps & services...", [this] { engine_.scan_startup(); });
                } else if (h.kind == 20) {
                    std::wstring chosen = pick_profile_file(true);
                    if (!chosen.empty()) {
                        run_async(L"Exporting profile...", [this, chosen] { engine_.export_profile_to(chosen); });
                    }
                } else if (h.kind == 21) {
                    std::wstring chosen = pick_profile_file(false);
                    if (!chosen.empty()) {
                        run_async(L"Importing & applying profile...", [this, chosen] {
                            auto r = engine_.import_profile_from(chosen);
                            if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                        });
                    }
                } else if (h.kind == 25) {
                    int idx = h.param;
                    run_async(L"Removing AppX package...", [this, idx] { engine_.remove_appx_item(static_cast<size_t>(idx)); });
                } else if (h.kind == 26) {
                    run_async(L"Scanning installed AppX packages...", [this] { engine_.scan_appx(); });
                } else if (h.kind == 27) {
                    int idx = h.param;
                    run_async(L"Disabling scheduled task...", [this, idx] { engine_.toggle_task(static_cast<size_t>(idx), false); });
                } else if (h.kind == 28) {
                    int idx = h.param;
                    run_async(L"Enabling scheduled task...", [this, idx] { engine_.toggle_task(static_cast<size_t>(idx), true); });
                } else if (h.kind == 29) {
                    run_async(L"Scanning scheduled tasks...", [this] { engine_.scan_tasks(); });
                } else if (h.kind == 43) {
                    int idx = h.param;
                    run_async(L"Running troubleshooter repair...", [this, idx] {
                        auto r = engine_.run_troubleshooter(static_cast<size_t>(idx));
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    });
                } else if (h.kind == 44) {
                    engine_.open_windows_restore_ui();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                } else if (h.kind == 46) {
                    run_async(L"Re-applying drifted tweaks...", [this] {
                        auto r = engine_.reapply_drifted();
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    });
                } else if (h.kind == 47) {
                    run_async(L"Refreshing live system health...", [this] {
                        engine_.refresh_health();
                    }, false, -1);
                }
                return 0;
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        case WM_APP_REFRESH:
            if (wp == 1) {
                if (pending_flash_idx_ >= 0) {
                    flash_tweak_idx_ = pending_flash_idx_;
                    flash_start_ms_ = qpc_now_ms();
                    pending_flash_idx_ = -1;
                    request_anim_frame();
                }
                if (pending_toast_on_done_) {
                    pending_toast_on_done_ = false;
                    std::wstring toast_msg = engine_.last_log();
                    show_toast(toast_msg, logic::classify_toast_kind(toast_msg));
                }
            }
            request_anim_frame();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;

        case WM_APP_EXIT_FOR_UPDATE:
            DestroyWindow(hwnd_);
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd_, &ps);
            render();
            EndPaint(hwnd_, &ps);
            return 0;
        }

        case WM_DESTROY:
            closing_.store(true);
            anim_running_ = false;
            remove_tray_icon();
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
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

    auto fill_rrect = [&](D2D1_RECT_F r, float rad, D2D1_COLOR_F col) {
        brush_->SetColor(col);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), brush_.ptr);
    };
    auto draw_rrect = [&](D2D1_RECT_F r, float rad, D2D1_COLOR_F col) {
        brush_->SetColor(col);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(r, rad, rad), brush_.ptr, 1.0f);
    };
    auto draw_text = [&](const std::wstring& txt, IDWriteTextFormat* fmt, D2D1_RECT_F r, D2D1_COLOR_F col) {
        brush_->SetColor(col);
        rt_->DrawTextW(txt.c_str(), static_cast<UINT32>(txt.size()), fmt, r, brush_.ptr);
    };

    brush_->SetColor(theme::kRail);
    rt_->FillRectangle(D2D1::RectF(0, 0, kRailW, sz.height - kFooterH), brush_.ptr);

    brush_->SetColor(theme::kBorder);
    rt_->DrawLine({kRailW, kTitleH}, {sz.width, kTitleH}, brush_.ptr, 1.0f);
    rt_->DrawLine({kRailW, 0}, {kRailW, sz.height - kFooterH}, brush_.ptr, 1.0f);
    rt_->DrawLine({0, sz.height - kFooterH}, {sz.width, sz.height - kFooterH}, brush_.ptr, 1.0f);

    // Clean Brand Card at top of the left rail
    D2D1_RECT_F brand_box{12, 12, kRailW - 12, 148};
    fill_rrect(brand_box, 10.0f, theme::kCard);
    bool brand_hot = !modal_open && pt_in_rect(mouse_dip_, brand_box);
    draw_rrect(brand_box, 10.0f, brand_hot ? theme::kBorderStrong : theme::kBorder);
    float mid_b = (brand_box.left + brand_box.right) * 0.5f;

    draw_app_logo({mid_b - 38.0f, brand_box.top + 10.0f, mid_b + 38.0f, brand_box.top + 86.0f});
    D2D1_RECT_F btxt{brand_box.left + 6, brand_box.top + 92.0f, brand_box.right - 6, brand_box.top + 118.0f};
    draw_text(L"FuckWindowsBai", font_brand_.ptr, btxt, theme::kText);
    draw_text(L"WINDOWS OPTIMIZER", font_group_.ptr, {brand_box.left + 14, brand_box.top + 118.0f, brand_box.right - 14, brand_box.bottom - 8.0f}, theme::kMuted);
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

    int procs = engine_.live_process_count();
    D2D1_RECT_F proc_pill{kRailW + 188, 15, kRailW + 306, 39};
    fill_rrect(proc_pill, 6.0f, theme::kCard);
    draw_rrect(proc_pill, 6.0f, theme::kBorder);
    draw_text(L"Processes: " + std::to_wstring(procs), font_badge_.ptr, proc_pill, theme::kSubtleText);

    auto draw_btn = [&](D2D1_RECT_F r, const std::wstring& label, D2D1_COLOR_F bg, D2D1_COLOR_F fg,
                        int kind, int param, bool clip_to_view = false) {
        D2D1_RECT_F hit_r = r;
        if (clip_to_view) {
            auto clipped = logic::clip_rect_vertical({r.left, r.top, r.right, r.bottom}, kTitleH + 1.0f, sz.height - bottom_bar_h - 1.0f);
            if (!clipped) return;
            hit_r = {clipped->left, clipped->top, clipped->right, clipped->bottom};
        }
        bool hot = !modal_open && pt_in_rect(mouse_dip_, hit_r);
        uint64_t hkey = make_hit_key(kind, param);
        if (hot) hovered_hit_key_ = hkey;
        float ht = 0.0f;
        if (auto it = hover_alphas_.find(hkey); it != hover_alphas_.end()) ht = it->second;
        else if (hot) ht = 0.25f;
        bool is_green = (fg.r == theme::kGreen.r && fg.g == theme::kGreen.g && fg.b == theme::kGreen.b);
        bool is_amber = (fg.r == theme::kAmber.r && fg.g == theme::kAmber.g && fg.b == theme::kAmber.b);
        D2D1_COLOR_F hover_bg = is_green ? theme::hex(0x183A26) : (is_amber ? theme::hex(0x332713) : theme::kCardHover);
        D2D1_COLOR_F base_border = is_green ? theme::kGreen : (is_amber ? theme::kAmber : theme::kBorder);
        D2D1_COLOR_F hover_border = is_green ? theme::kGreen : (is_amber ? theme::kAmber : theme::kBorderStrong);
        fill_rrect(r, 6.0f, lerp_color(bg, hover_bg, ht));
        draw_rrect(r, 6.0f, lerp_color(base_border, hover_border, ht));
        draw_text(label, font_badge_.ptr, r, fg);
        hits_.push_back({hit_r, kind, param});
    };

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
    draw_btn({right_x - 48, 12, right_x, 42}, L"Tray", theme::kCard, theme::kMuted, 32, 0);
    right_x -= 56.0f;

    std::wstring upd_label = uinfo.available ? (L"Update " + uinfo.latest_version) : L"Check Update";
    draw_btn({right_x - 112, 12, right_x, 42}, upd_label,
             uinfo.available ? theme::kBtnPrimary : theme::kCard,
             uinfo.available ? theme::kText : theme::kText, 10, 0);
    right_x -= 122.0f;

    // Amber Drift count pill in Top Bar when Windows resets any applied baseline tweaks
    const size_t top_drift = engine_.drifted_count();
    float search_l = kRailW + 318.0f;
    if (top_drift > 0) {
        draw_btn({kRailW + 314.0f, 15.0f, kRailW + 396.0f, 39.0f},
                 L"Drift: " + std::to_wstring(top_drift),
                 theme::kAmberBg, theme::kAmber, 48, 0);
        search_l = kRailW + 404.0f;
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
    for (int i = 0; i < kNavCount; ++i) {
        D2D1_RECT_F nr{12, nav_y, kRailW - 12, nav_y + 42.0f};
        bool sel = (!in_search_mode && selected_nav_ == i);
        bool hot = !modal_open && pt_in_rect(mouse_dip_, nr);
        if (sel || hot) fill_rrect(nr, 8.0f, sel ? theme::kCardHover : theme::kCard);
        if (sel && nav_indicator_y_ < 0.0f) {
            nav_indicator_y_ = nr.top + 8.0f;
        }
        draw_text(kNavLabels[i], font_body_.ptr, {nr.left + 14, nr.top + 10, nr.right - 56, nr.bottom - 6}, sel ? theme::kText : theme::kMuted);

        std::wstring cnt;
        bool all_done = false;
        if (i == kNavPerf) {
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
        draw_text(cnt, font_badge_.ptr, {nr.right - 56, nr.top + 10, nr.right - 6, nr.bottom - 10}, all_done ? theme::kGreen : theme::kMuted);
        hits_.push_back({nr, 1, i});
        nav_y += 48.0f;
    }
    if (!in_search_mode && nav_indicator_y_ >= 0.0f) {
        float iy = logic::snap_px(nav_indicator_y_, static_cast<float>(dpi_));
        brush_->SetColor(theme::kGreen);
        rt_->FillRoundedRectangle(D2D1::RoundedRect({12.0f, iy, 15.5f, iy + 26.0f}, 1.5f, 1.5f), brush_.ptr);
    }

    // Sidebar Bottom Quick Controls (Toggle Switches + Export/Import Profile)
    const float rail_bot_top = sz.height - kFooterH - 118.0f;
    if (rail_bot_top > nav_y + 12.0f) {
        brush_->SetColor(theme::kBorder);
        rt_->DrawLine({14.0f, rail_bot_top}, {kRailW - 14.0f, rail_bot_top}, brush_.ptr, 1.0f);

        auto draw_rail_toggle = [&](float y, const wchar_t* label, bool is_on, float thumb_t, int kind) {
            D2D1_RECT_F row{12.0f, y, kRailW - 12.0f, y + 30.0f};
            bool hot = !modal_open && pt_in_rect(mouse_dip_, row);
            if (hot) fill_rrect(row, 6.0f, theme::kCard);
            draw_text(std::wstring(label) + (is_on ? L": ON" : L": OFF"), font_small_.ptr,
                      {row.left + 8.0f, row.top + 6.0f, row.right - 46.0f, row.bottom - 4.0f},
                      is_on ? theme::kGreen : theme::kMuted);
            D2D1_RECT_F sw{row.right - 40.0f, row.top + 6.0f, row.right - 6.0f, row.top + 24.0f};
            fill_rrect(sw, 9.0f, is_on ? theme::kGreen : theme::kBtnPrimary);
            draw_rrect(sw, 9.0f, is_on ? theme::kGreen : theme::kBorderStrong);
            float cx = (sw.left + 9.0f) + ((sw.right - 9.0f) - (sw.left + 9.0f)) * std::clamp(thumb_t, 0.0f, 1.0f);
            float cy = (sw.top + sw.bottom) * 0.5f;
            brush_->SetColor(theme::kText);
            rt_->FillEllipse(D2D1::Ellipse({cx, cy}, 6.0f, 6.0f), brush_.ptr);
            hits_.push_back({row, kind, 0});
        };

        draw_rail_toggle(rail_bot_top + 8.0f,  L"Game Booster",   engine_.game_booster_enabled(), booster_thumb_,   30);
        draw_rail_toggle(rail_bot_top + 40.0f, L"Auto-Purge RAM", engine_.auto_purge_enabled(),   autopurge_thumb_, 31);

        float py = rail_bot_top + 78.0f;
        float half_w = (kRailW - 30.0f) * 0.5f;
        draw_btn({12.0f, py, 12.0f + half_w, py + 28.0f}, L"Export Profile", theme::kCard, theme::kSubtleText, 20, 0);
        draw_btn({18.0f + half_w, py, kRailW - 12.0f, py + 28.0f}, L"Import Profile", theme::kCard, theme::kSubtleText, 21, 0);
    }

    // Main content viewport
    D2D1_RECT_F view_rc{kRailW + 1, kTitleH + 1, sz.width - 1, sz.height - bottom_bar_h - 1};
    rt_->PushAxisAlignedClip(view_rc, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    float content_y = 14.0f;
    const float card_l = kRailW + 18.0f;
    const float card_r = sz.width - 22.0f;
    const float card_h = 112.0f;
    const double now_ms = qpc_now_ms();
    const float snapped_scroll_y = logic::snap_px(scroll_y_, static_cast<float>(dpi_));
    const int cur_active_idx = active_tweak_idx_.load();

    auto draw_tweak_card = [&](const TweakView& tv) {
        visible_tweak_indices_.push_back(static_cast<int>(tv.index));
        float y = kTitleH + content_y - snapped_scroll_y;
        D2D1_RECT_F cr{card_l, y, card_r, y + card_h};
        if (cr.bottom >= kTitleH && cr.top <= sz.height - bottom_bar_h) {
            const wchar_t* st_lbl = L"Default";
            D2D1_COLOR_F st_col = theme::kMuted;
            D2D1_COLOR_F st_bg = theme::kBg;
            switch (tv.state) {
                case TweakState::Applied:      st_lbl = L"Applied";       st_col = theme::kGreen; st_bg = theme::kGreenBg; break;
                case TweakState::Partial:      st_lbl = L"Partial";       st_col = theme::kAmber; st_bg = theme::kAmberBg; break;
                case TweakState::RebootNeeded: st_lbl = L"Reboot Needed"; st_col = theme::kAmber; st_bg = theme::kAmberBg; break;
                case TweakState::Error:        st_lbl = L"Error";         st_col = theme::kRed;   st_bg = theme::kRedBg;   break;
                default: break;
            }

            const bool is_running = (cur_active_idx == static_cast<int>(tv.index));
            const bool is_flashing = (flash_tweak_idx_ == static_cast<int>(tv.index) &&
                                      now_ms >= flash_start_ms_ && (now_ms - flash_start_ms_) < 1200.0);
            bool card_hot = !modal_open && pt_in_rect(mouse_dip_, cr);
            if (card_hot) hovered_card_idx_ = static_cast<int>(tv.index);
            float card_ht = 0.0f;
            if (auto it = card_hover_alphas_.find(static_cast<int>(tv.index)); it != card_hover_alphas_.end()) {
                card_ht = it->second;
            }
            bool card_kbd_focus = (!modal_open && focused_tweak_idx_ == static_cast<int>(tv.index));
            float hi = card_kbd_focus ? 1.0f : card_ht;
            D2D1_COLOR_F card_bg = lerp_color(theme::kCard, theme::kCardHover, hi * 0.65f);
            D2D1_COLOR_F card_border = card_kbd_focus ? theme::kText : lerp_color(theme::kBorder, theme::kBorderStrong, card_ht);
            if (is_running) {
                float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(std::fmod(now_ms, 1000.0)) * 0.006283f);
                card_bg = theme::kCardHover;
                card_border = D2D1::ColorF(theme::kText.r, theme::kText.g, theme::kText.b, 0.45f + 0.55f * pulse);
            } else if (is_flashing) {
                float t = 1.0f - static_cast<float>(now_ms - flash_start_ms_) / 1200.0f;
                D2D1_COLOR_F glow = (tv.state == TweakState::Error) ? theme::kRed :
                                    (tv.state == TweakState::RebootNeeded ? theme::kAmber : theme::kGreen);
                card_bg = theme::kCardHover;
                card_border = D2D1::ColorF(glow.r, glow.g, glow.b, 0.35f + 0.65f * t);
            }

            fill_rrect(cr, 10.0f, card_bg);
            brush_->SetColor(card_border);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(cr, 10.0f, 10.0f), brush_.ptr, (is_running || is_flashing) ? 1.8f : 1.0f);

            const float text_r = cr.right - 216.0f;
            draw_text(tv.name, font_title_.ptr, {cr.left + 16.0f, cr.top + 10.0f, text_r, cr.top + 34.0f}, theme::kText);
            draw_text(tv.description, font_small_.ptr, {cr.left + 16.0f, cr.top + 36.0f, text_r, cr.top + 74.0f}, theme::kMuted);

            // Bottom-left status pill row + concise live detail
            float px = cr.left + 16.0f;
            const float py = cr.bottom - 30.0f;
            const float ph = 22.0f;
            float st_w = (tv.state == TweakState::RebootNeeded) ? 104.0f : (is_running ? 84.0f : 68.0f);
            D2D1_RECT_F badge{px, py, px + st_w, py + ph};
            fill_rrect(badge, 5.0f, is_running ? theme::kBtnPrimary : st_bg);
            draw_rrect(badge, 5.0f, is_running ? theme::kText : (tv.state == TweakState::Default ? theme::kBorder : st_col));
            draw_text(is_running ? L"Working..." : st_lbl, font_badge_.ptr, badge, is_running ? theme::kText : st_col);
            px += st_w + 8.0f;

            if (tv.is_optional) {
                D2D1_RECT_F opt_rc{px, py, px + 114.0f, py + ph};
                fill_rrect(opt_rc, 5.0f, theme::kAmberBg);
                draw_rrect(opt_rc, 5.0f, theme::kAmber);
                draw_text(L"Caution: Optional", font_badge_.ptr, opt_rc, theme::kAmber);
                px += 122.0f;
            }

            if (text_r - px > 60.0f) {
                draw_text(is_running ? L"Applying changes..." : tv.detail, font_small_.ptr,
                          {px + 2.0f, py + 2.0f, text_r, py + ph + 2.0f}, is_running ? theme::kText : theme::kMuted);
            }

            // Sleek horizontal action button group aligned on the right: [Apply] [Revert] [?]
            const float btn_y1 = cr.top + (card_h - 32.0f) * 0.5f;
            const float btn_y2 = btn_y1 + 32.0f;
            const bool card_applied = (tv.state == TweakState::Applied);
            draw_btn({cr.right - 200.0f, btn_y1, cr.right - 126.0f, btn_y2}, L"Apply",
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
        float fy = kTitleH + content_y - scroll_y_;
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
                float hy = kTitleH + content_y - scroll_y_;
                if (hy + 26.0f >= kTitleH && hy <= sz.height - bottom_bar_h) {
                    draw_text(category_label(tv.category), font_title_.ptr, {card_l + 2, hy, card_r, hy + 24.0f}, theme::kText);
                }
                content_y += 28.0f;
            }
            draw_tweak_card(tv);
            ++shown;
        }
        if (shown == 0) {
            float ey = kTitleH + content_y - scroll_y_;
            draw_text(L"No tweaks match the current search or filter.", font_body_.ptr, {card_l + 4, ey, card_r, ey + 30.0f}, theme::kMuted);
            content_y += 40.0f;
        }
    }
    // ==================== 0. PERFORMANCE & 1. DEBLOAT ====================
    else if (selected_nav_ == kNavPerf || selected_nav_ == kNavDebloat) {
        const bool is_perf = (selected_nav_ == kNavPerf);
        const int sub_count = 4;
        const int active_sub = is_perf ? perf_sub_ : debloat_sub_;
        const int active_cat = logic::map_nav_to_category(selected_nav_, active_sub);

        // Clean underline-style horizontal sub-tabs + Apply/Revert Category buttons
        float ty = kTitleH + content_y - scroll_y_;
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
        float hy = kTitleH + content_y - scroll_y_;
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
            fill_rrect(pbg, 4.0f, theme::kBg);
            float fw = (pbg.right - pbg.left) * safe_ratio;
            if (fw > 3.0f) {
                fill_rrect({pbg.left, pbg.top, pbg.left + fw, pbg.bottom}, 4.0f, theme::kGreen);
            }
        }
        content_y += 56.0f;

        for (const auto& tv : items) {
            if (static_cast<int>(tv.category) != active_cat) continue;
            draw_tweak_card(tv);
        }
    }
    // ==================== 2. LIVE TOOLS (Background Guard + Startup, AppX, Tasks, Troubleshooter) ====================
    else if (selected_nav_ == kNavTools) {
        // Categorized Live Background Guard + Per-Game Auto-Profiles strip
        float gy = kTitleH + content_y - snapped_scroll_y;
        D2D1_RECT_F guard_rc{card_l, gy, card_r, gy + 64.0f};
        if (guard_rc.bottom >= kTitleH && guard_rc.top <= sz.height - bottom_bar_h) {
            fill_rrect(guard_rc, 8.0f, theme::kCard);
            draw_rrect(guard_rc, 8.0f, theme::kBorder);
            draw_text(L"Live Background Guard & Per-Game Auto-Profiles", font_body_.ptr,
                      {guard_rc.left + 14, guard_rc.top + 8, guard_rc.right - 498, guard_rc.top + 30}, theme::kText);
            std::wstring bprof = engine_.active_booster_profile();
            bool boosted = !engine_.active_boosted_game().empty();
            draw_text(bprof, font_small_.ptr,
                      {guard_rc.left + 14, guard_rc.top + 34, guard_rc.right - 498, guard_rc.bottom - 6},
                      boosted ? theme::kGreen : theme::kMuted);
            bool b_on = engine_.game_booster_enabled();
            bool ap_on = engine_.auto_purge_enabled();
            float bx = guard_rc.right - 486.0f;
            draw_btn({bx, guard_rc.top + 16, bx + 150, guard_rc.bottom - 16},
                     b_on ? L"Game Booster: ON" : L"Game Booster: OFF",
                     b_on ? theme::kGreenBg : theme::kBg, b_on ? theme::kGreen : theme::kMuted, 30, 0, true);
            bx += 158.0f;
            draw_btn({bx, guard_rc.top + 16, bx + 156, guard_rc.bottom - 16},
                     ap_on ? L"Auto-Purge RAM: ON" : L"Auto-Purge RAM: OFF",
                     ap_on ? theme::kGreenBg : theme::kBg, ap_on ? theme::kGreen : theme::kMuted, 31, 0, true);
            bx += 164.0f;
            draw_btn({bx, guard_rc.top + 16, guard_rc.right - 12, guard_rc.bottom - 16},
                     L"Purge Standby Now", theme::kCard, theme::kText, 42, 0, true);
        }
        content_y += 72.0f;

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

        float ty = kTitleH + content_y - scroll_y_;
        if (ty + 40.0f >= kTitleH && ty <= sz.height - bottom_bar_h) {
            float avail_w = card_r - card_l;
            float sw = std::clamp((avail_w - 3.0f * 8.0f) / 4.0f, 150.0f, 196.0f);
            float tx = card_l;
            for (int s = 0; s < 4; ++s) {
                std::wstring slbl = kToolsSubLabels[s];
                if (s == 0) slbl += L" (" + std::to_wstring(startup_items.size()) + L")";
                else if (s == 1 && !appx_items.empty()) slbl += L" (" + std::to_wstring(appx_items.size()) + L")";
                else if (s == 2 && !task_items.empty()) slbl += L" (" + std::to_wstring(task_items.size()) + L")";
                else if (s == 3) slbl += L" (" + std::to_wstring(repair_items.size()) + L")";
                bool sel = (tools_sub_ == s);
                draw_btn({tx, ty, tx + sw, ty + 34.0f}, slbl,
                         sel ? (s == 3 ? theme::kAmberBg : theme::kBtnPrimary) : theme::kCard,
                         sel ? (s == 3 ? theme::kAmber : theme::kText) : theme::kMuted, 39, s, true);
                tx += sw + 8.0f;
            }
        }
        content_y += 46.0f;

        if (tools_sub_ == 0) {
            float by = kTitleH + content_y - scroll_y_;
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
                    float hy = kTitleH + content_y - scroll_y_;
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
            float by = kTitleH + content_y - scroll_y_;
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
            float by = kTitleH + content_y - scroll_y_;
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
            float by = kTitleH + content_y - scroll_y_;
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

            const float rcard_h = 96.0f;
            for (const auto& rp : repair_items) {
                float y = kTitleH + content_y - snapped_scroll_y;
                D2D1_RECT_F cr{card_l, y, card_r, y + rcard_h};
                if (cr.bottom >= kTitleH && cr.top <= sz.height - bottom_bar_h) {
                    fill_rrect(cr, 10.0f, theme::kCard);
                    draw_rrect(cr, 10.0f, theme::kBorder);
                    fill_rrect({cr.left + 1.5f, cr.top + 10.0f, cr.left + 5.0f, cr.bottom - 10.0f}, 2.0f,
                               rp.reboot_recommended ? theme::kAmber : theme::kBorderStrong);

                    draw_text(rp.title, font_title_.ptr, {cr.left + 16, cr.top + 8, cr.right - 230, cr.top + 34}, theme::kText);
                    draw_text(rp.symptom, font_small_.ptr, {cr.left + 16, cr.top + 34, cr.right - 230, cr.top + 62}, theme::kMuted);
                    draw_text(L"Fix: " + rp.fix_detail, font_small_.ptr, {cr.left + 16, cr.top + 64, cr.right - 230, cr.top + 90}, theme::kSubtleText);

                    if (rp.reboot_recommended) {
                        D2D1_RECT_F rb{cr.right - 220, cr.top + 32, cr.right - 118, cr.top + 56};
                        fill_rrect(rb, 5.0f, theme::kAmberBg);
                        draw_rrect(rb, 5.0f, theme::kAmber);
                        draw_text(L"Reboot Rec.", font_badge_.ptr, rb, theme::kAmber);
                    }
                    draw_btn({cr.right - 110, cr.top + 28, cr.right - 14, cr.top + 62},
                             L"Run Fix", theme::kBtnPrimary, theme::kText, 43, static_cast<int>(rp.index), true);
                }
                content_y += rcard_h + 10.0f;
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

        std::wstring hw_line = sys.one_line();
        draw_section_card(
            L"System Overview & One-Click Safe Gaming Preset",
            hw_line.c_str(),
            theme::kText,
            [&](D2D1_RECT_F cr) {
                std::wstring plbl = L"Safe Gaming Optimization: " + std::to_wstring(rec_done) + L" / " +
                                    std::to_wstring(rec_total) + L" (" + std::to_wstring(static_cast<int>(ratio * 100.0f)) + L"%)";
                draw_text(plbl, font_small_.ptr, {cr.left + 18, cr.top + 60, cr.left + 324, cr.top + 82}, theme::kText);
                D2D1_RECT_F pbg{cr.left + 330, cr.top + 65, cr.right - 18, cr.top + 77};
                fill_rrect(pbg, 6.0f, theme::kBg);
                draw_rrect(pbg, 6.0f, theme::kBorder);
                float fw = (pbg.right - pbg.left) * ratio;
                bool safe_all_applied = (rec_total > 0 && rec_done == rec_total);
                if (fw > 3.0f) {
                    fill_rrect({pbg.left, pbg.top, pbg.left + fw, pbg.bottom}, 6.0f, safe_all_applied ? theme::kGreen : theme::kText);
                }
                draw_btn({cr.left + 18, cr.bottom - 38, cr.left + 178, cr.bottom - 8}, L"Apply Safe Preset",
                         safe_all_applied ? theme::kGreenBg : theme::kBtnPrimary,
                         safe_all_applied ? theme::kGreen : theme::kText, 5, 0, true);
                draw_btn({cr.left + 188, cr.bottom - 38, cr.left + 328, cr.bottom - 8}, L"Revert All Tweaks", theme::kBg, theme::kMuted, 6, 0, true);
                draw_btn({cr.left + 338, cr.bottom - 38, cr.left + 498, cr.bottom - 8}, L"Audit Changed (" + std::to_wstring(applied_all) + L")", theme::kCard, theme::kText, 22, 1, true);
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
                draw_btn({cr.left + 18, cr.bottom - 38, cr.left + 196, cr.bottom - 8},
                         drift_cnt > 0 ? (L"Re-Apply Drifted (" + std::to_wstring(drift_cnt) + L")") : L"No Drift Detected",
                         drift_cnt > 0 ? theme::kAmberBg : theme::kGreenBg,
                         drift_cnt > 0 ? theme::kAmber : theme::kGreen, 46, 0, true);
            }, 106.0f);

        draw_section_card(
            L"Custom Optimization Profiles (JSON)",
            L"Save your exact applied tweaks to a portable .json file or import a saved profile after a fresh Windows install.",
            theme::kBtnPrimary,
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
    max_scroll_ = std::max(0.0f, content_y + 12.0f - view_h);
    if (scroll_y_ > max_scroll_) scroll_y_ = max_scroll_;

    if (max_scroll_ > 1.0f && view_h > 40.0f) {
        float track_h = view_h - 16.0f;
        float thumb_h = std::max(32.0f, track_h * (view_h / (content_y + 12.0f)));
        float thumb_y = kTitleH + 8.0f + (track_h - thumb_h) * (scroll_y_ / max_scroll_);
        fill_rrect({sz.width - 10.0f, thumb_y, sz.width - 5.0f, thumb_y + thumb_h}, 2.5f, theme::kBorder);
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
        draw_btn({rb.right - 166, rb.top + 4, rb.right - 44, rb.bottom - 4}, L"Restart PC Now", theme::kAmber, theme::kBg, 33, 0);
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

    // High-Visibility Animated Busy Pill (when applying/reverting tweaks or running repairs)
    if (busy_.load() && prog < 0.0f) {
        float pw = std::min(460.0f, sz.width - kRailW - 48.0f);
        float px = kRailW + (sz.width - kRailW - pw) * 0.5f;
        float py = sz.height - bottom_bar_h - 62.0f;
        D2D1_RECT_F pill_rc{px, py, px + pw, py + 48.0f};
        fill_rrect({pill_rc.left + 2, pill_rc.top + 4, pill_rc.right + 2, pill_rc.bottom + 4}, 10.0f, D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.45f));
        fill_rrect(pill_rc, 10.0f, theme::hex(0x161B24, 0.97f));
        draw_rrect(pill_rc, 10.0f, theme::kBorderStrong);

        // Pulsing dot + busy label
        float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(std::fmod(now_ms, 900.0)) * 0.00698f);
        brush_->SetColor(D2D1::ColorF(theme::kText.r, theme::kText.g, theme::kText.b, 0.35f + 0.65f * pulse));
        rt_->FillEllipse(D2D1::Ellipse({pill_rc.left + 20.0f, pill_rc.top + 18.0f}, 5.5f, 5.5f), brush_.ptr);
        draw_text(foot, font_body_.ptr, {pill_rc.left + 34.0f, pill_rc.top + 8.0f, pill_rc.right - 14.0f, pill_rc.top + 30.0f}, theme::kText);

        // Animated indeterminate progress bar
        D2D1_RECT_F trk{pill_rc.left + 14.0f, pill_rc.bottom - 10.0f, pill_rc.right - 14.0f, pill_rc.bottom - 5.0f};
        fill_rrect(trk, 2.5f, theme::kBg);
        float tw = trk.right - trk.left;
        float seg_w = tw * 0.32f;
        float phase = static_cast<float>(std::fmod(now_ms, 1200.0)) / 1200.0f;
        float seg_l = trk.left + (tw - seg_w) * (0.5f - 0.5f * std::cos(phase * 6.28318f));
        fill_rrect({seg_l, trk.top, seg_l + seg_w, trk.bottom}, 2.5f, theme::kText);
    }

    // Animated Slide-In Toast Notification (shows clearly when any tweak/repair finishes)
    if (!toast_text_.empty() && prog < 0.0f && !busy_.load()) {
        auto ts = logic::compute_toast_state(now_ms >= toast_start_ms_ ? static_cast<unsigned long long>(now_ms - toast_start_ms_) : 0ULL, 4500ULL);
        if (ts.visible) {
            float tw = std::min(460.0f, sz.width - kRailW - 44.0f);
            float th = 64.0f;
            float tx = sz.width - tw - 20.0f;
            float ty = sz.height - bottom_bar_h - th - 14.0f + ts.slide_offset;
            D2D1_RECT_F trc{tx, ty, tx + tw, ty + th};

            D2D1_COLOR_F acc = theme::kBorderStrong;
            D2D1_COLOR_F badge_fg = theme::kText;
            const wchar_t* tag = L"INFO";
            if (toast_kind_ == 1)      { acc = theme::kGreen;        badge_fg = theme::kGreen; tag = L"DONE"; }
            else if (toast_kind_ == 2) { acc = theme::kAmber;        badge_fg = theme::kAmber; tag = L"WARNING"; }
            else if (toast_kind_ == 3) { acc = theme::kRed;          badge_fg = theme::kRed;   tag = L"ERROR"; }

            fill_rrect({trc.left + 2, trc.top + 4, trc.right + 2, trc.bottom + 4}, 10.0f, D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.45f * ts.alpha));
            fill_rrect(trc, 10.0f, theme::hex(0x0F172A, 0.96f * ts.alpha));
            draw_rrect(trc, 10.0f, D2D1::ColorF(acc.r, acc.g, acc.b, ts.alpha));
            fill_rrect({trc.left + 1.5f, trc.top + 8.0f, trc.left + 5.5f, trc.bottom - 10.0f}, 2.0f, D2D1::ColorF(acc.r, acc.g, acc.b, ts.alpha));

            D2D1_RECT_F badge{trc.left + 14.0f, trc.top + 14.0f, trc.left + 74.0f, trc.top + 36.0f};
            draw_rrect(badge, 5.0f, D2D1::ColorF(acc.r, acc.g, acc.b, ts.alpha));
            draw_text(tag, font_badge_.ptr, badge, D2D1::ColorF(badge_fg.r, badge_fg.g, badge_fg.b, ts.alpha));

            draw_text(toast_text_, font_small_.ptr, {trc.left + 84.0f, trc.top + 10.0f, trc.right - 14.0f, trc.bottom - 12.0f},
                      D2D1::ColorF(theme::kText.r, theme::kText.g, theme::kText.b, ts.alpha));

            // Shrinking auto-dismiss countdown bar
            float bw = (trc.right - trc.left - 20.0f) * ts.remaining_ratio;
            if (bw > 2.0f) {
                fill_rrect({trc.left + 10.0f, trc.bottom - 6.0f, trc.left + 10.0f + bw, trc.bottom - 2.5f},
                           1.5f, D2D1::ColorF(acc.r, acc.g, acc.b, 0.85f * ts.alpha));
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
            fill_rrect(bar_fg, 8.0f, clamped_p >= 0.95f ? theme::kText : theme::kText);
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

    // Modals (Info, Advanced Restore Point Confirm, Log Viewer, What's New, About) with smooth fade + scale-in
    modal_rect_ = {};
    const float ma = std::clamp(modal_anim_, 0.01f, 1.0f);
    const float mscale = logic::lerp_float(0.95f, 1.0f, ma);
    const D2D1_POINT_2F mcenter{sz.width * 0.5f, sz.height * 0.5f};
    auto begin_modal_frame = [&](float backdrop_alpha) {
        brush_->SetColor(D2D1::ColorF(0.0f, 0.0f, 0.0f, backdrop_alpha * ma));
        rt_->FillRectangle({0, 0, sz.width, sz.height}, brush_.ptr);
        rt_->SetTransform(D2D1::Matrix3x2F::Scale(mscale, mscale, mcenter));
    };
    if (info_modal_idx_ >= 0 && static_cast<size_t>(info_modal_idx_) < items.size()) {
        const auto& tv = items[static_cast<size_t>(info_modal_idx_)];
        begin_modal_frame(0.72f);

        float mw = std::min(780.0f, sz.width - 48.0f);
        float mh = std::min(580.0f, sz.height - 48.0f);
        D2D1_RECT_F m{sz.width * 0.5f - mw * 0.5f, sz.height * 0.5f - mh * 0.5f,
                      sz.width * 0.5f + mw * 0.5f, sz.height * 0.5f + mh * 0.5f};
        modal_rect_ = m;
        fill_rrect(m, 12.0f, theme::kCard);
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

        if (modal_max_scroll_ > 1.0f && sv_h > 40.0f) {
            float track_h = sv_h - 8.0f;
            float thumb_h = std::max(28.0f, track_h * (sv_h / (sec_y + 4.0f)));
            float thumb_y = sv.top + 4.0f + (track_h - thumb_h) * (modal_scroll_y_ / modal_max_scroll_);
            fill_rrect({sv.right - 6.0f, thumb_y, sv.right - 1.5f, thumb_y + thumb_h}, 2.0f, theme::kBorder);
        }

        rt_->PopAxisAlignedClip();

        // Modal footer bar: Live detail + quick Apply / Revert / Close buttons
        brush_->SetColor(theme::kBorder);
        rt_->DrawLine({m.left + 18, m.bottom - 52}, {m.right - 18, m.bottom - 52}, brush_.ptr, 1.0f);
        draw_text(L"Live: " + tv.detail, font_small_.ptr, {m.left + 22, m.bottom - 40, m.right - 310, m.bottom - 14}, theme::kMuted);

        auto draw_mbtn = [&](D2D1_RECT_F r, const wchar_t* lbl, D2D1_COLOR_F bg, D2D1_COLOR_F fg, int kind) {
            bool hot = pt_in_rect(mouse_dip_, r);
            fill_rrect(r, 6.0f, hot ? theme::kCardHover : bg);
            draw_rrect(r, 6.0f, hot ? theme::kBorderStrong : theme::kBorder);
            draw_text(lbl, font_badge_.ptr, r, fg);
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
        fill_rrect(m, 10.0f, theme::kCard);
        draw_rrect(m, 10.0f, theme::kAmber);

        draw_text(L"Advanced Feature — Create Restore Point?", font_title_.ptr, {m.left + 22, m.top + 14, m.right - 64, m.top + 46}, theme::kAmber);
        D2D1_RECT_F close_r{m.right - 46, m.top + 14, m.right - 16, m.top + 42};
        fill_rrect(close_r, 6.0f, theme::kBg);
        draw_rrect(close_r, 6.0f, theme::kBorder);
        draw_text(L"X", font_badge_.ptr, close_r, theme::kText);
        hits_.push_back({close_r, 12, 0});

        draw_text(tv.name, font_title_.ptr, {m.left + 22, m.top + 52, m.right - 22, m.top + 80}, theme::kText);
        draw_text(tv.safety_note, font_body_.ptr, {m.left + 22, m.top + 86, m.right - 22, m.bottom - 68}, theme::kMuted);

        auto draw_mbtn = [&](D2D1_RECT_F r, const wchar_t* lbl, D2D1_COLOR_F bg, D2D1_COLOR_F fg, int kind) {
            bool hot = pt_in_rect(mouse_dip_, r);
            fill_rrect(r, 6.0f, hot ? theme::kCardHover : bg);
            draw_rrect(r, 6.0f, hot ? theme::kBorderStrong : theme::kBorder);
            draw_text(lbl, font_badge_.ptr, r, fg);
            hits_.push_back({r, kind, 0});
        };
        draw_mbtn({m.left + 22, m.bottom - 52, m.left + 258, m.bottom - 18}, L"Create Restore Point & Apply", theme::kBtnPrimary, theme::kText, 13);
        draw_mbtn({m.left + 268, m.bottom - 52, m.left + 448, m.bottom - 18}, L"Apply Without Restore Pt", theme::kBtnPrimary, theme::kText, 14);
        draw_mbtn({m.right - 120, m.bottom - 52, m.right - 22, m.bottom - 18}, L"Cancel", theme::kBg, theme::kMuted, 12);
    } else if (log_modal_open_) {
        begin_modal_frame(0.68f);

        D2D1_RECT_F m{sz.width * 0.5f - 380, sz.height * 0.5f - 230, sz.width * 0.5f + 380, sz.height * 0.5f + 230};
        modal_rect_ = m;
        fill_rrect(m, 10.0f, theme::kCard);
        draw_rrect(m, 10.0f, theme::kBorderStrong);

        draw_text(L"Persistent Session Action Log", font_title_.ptr, {m.left + 20, m.top + 12, m.right - 64, m.top + 42}, theme::kText);
        draw_text(engine_.log_file_path(), font_small_.ptr, {m.left + 20, m.top + 42, m.right - 20, m.top + 60}, theme::kBtnPrimary);

        D2D1_RECT_F close_r{m.right - 46, m.top + 14, m.right - 16, m.top + 42};
        fill_rrect(close_r, 6.0f, theme::kBg);
        draw_rrect(close_r, 6.0f, theme::kBorder);
        draw_text(L"X", font_badge_.ptr, close_r, theme::kText);
        hits_.push_back({close_r, 12, 0});

        auto lines = engine_.log_lines();
        std::wstring joined;
        size_t start = (lines.size() > 18) ? (lines.size() - 18) : 0;
        for (size_t i = start; i < lines.size(); ++i) {
            joined += lines[i] + L"\n";
        }
        if (joined.empty()) joined = L"No actions logged yet in this session.";
        draw_text(joined, font_small_.ptr, {m.left + 20, m.top + 68, m.right - 20, m.bottom - 16}, theme::kMuted);
    } else if (whats_new_modal_open_) {
        begin_modal_frame(0.70f);

        D2D1_RECT_F m{sz.width * 0.5f - 375, sz.height * 0.5f - 265, sz.width * 0.5f + 375, sz.height * 0.5f + 265};
        modal_rect_ = m;
        fill_rrect(m, 12.0f, theme::kCard);
        draw_rrect(m, 12.0f, theme::kBorderStrong);

        draw_text(L"What's New in FuckWindowsBai", font_title_.ptr, {m.left + 22, m.top + 14, m.right - 64, m.top + 42}, theme::kText);
        draw_text(L"Showing the 3 most recent updates", font_small_.ptr, {m.left + 22, m.top + 42, m.right - 64, m.top + 60}, theme::kText);

        D2D1_RECT_F close_r{m.right - 46, m.top + 14, m.right - 16, m.top + 42};
        fill_rrect(close_r, 6.0f, theme::kBg);
        draw_rrect(close_r, 6.0f, theme::kBorder);
        draw_text(L"X", font_badge_.ptr, close_r, theme::kText);
        hits_.push_back({close_r, 12, 0});

        auto notes = logic::recent_changelog(3);
        float cy = m.top + 68.0f;
        const float ch = 132.0f;
        for (size_t i = 0; i < notes.size(); ++i) {
            const auto& n = notes[i];
            D2D1_RECT_F cr{m.left + 20, cy, m.right - 20, cy + ch};
            D2D1_COLOR_F acc = (i == 0) ? theme::kText : (i == 1 ? theme::kBtnPrimary : theme::kMuted);
            fill_rrect(cr, 8.0f, theme::kBg);
            draw_rrect(cr, 8.0f, i == 0 ? theme::kBorderStrong : theme::kBorder);
            fill_rrect({cr.left + 1.5f, cr.top + 8, cr.left + 5.0f, cr.bottom - 8}, 2.0f, acc);

            D2D1_RECT_F vp{cr.left + 14, cr.top + 10, cr.left + 76, cr.top + 32};
            fill_rrect(vp, 5.0f, i == 0 ? theme::kBtnPrimary : theme::kCard);
            draw_rrect(vp, 5.0f, acc);
            draw_text(std::wstring(n.version), font_badge_.ptr, vp, acc);

            float head_x = cr.left + 84;
            if (i == 0) {
                D2D1_RECT_F lp{cr.left + 82, cr.top + 10, cr.left + 140, cr.top + 32};
                fill_rrect(lp, 5.0f, theme::kBtnPrimary);
                draw_rrect(lp, 5.0f, theme::kText);
                draw_text(L"LATEST", font_badge_.ptr, lp, theme::kText);
                head_x = cr.left + 148;
            }
            draw_text(std::wstring(n.headline), font_title_.ptr, {head_x, cr.top + 8, cr.right - 12, cr.top + 34}, theme::kText);

            std::wstring bullets;
            for (const auto& h : n.highlights) {
                bullets += L"- ";
                bullets += h;
                bullets += L"\n";
            }
            draw_text(bullets, font_small_.ptr, {cr.left + 16, cr.top + 38, cr.right - 14, cr.bottom - 6}, theme::kMuted);
            cy += ch + 10.0f;
        }

        D2D1_RECT_F ok_r{m.right - 116, m.bottom - 42, m.right - 20, m.bottom - 12};
        bool ok_hot = pt_in_rect(mouse_dip_, ok_r);
        fill_rrect(ok_r, 6.0f, ok_hot ? theme::kCardHover : theme::kBtnPrimary);
        draw_rrect(ok_r, 6.0f, ok_hot ? theme::kBorderStrong : theme::kBorder);
        draw_text(L"Got it", font_badge_.ptr, ok_r, theme::kText);
        hits_.push_back({ok_r, 12, 0});
    } else if (about_modal_open_) {
        begin_modal_frame(0.65f);

        D2D1_RECT_F m{sz.width * 0.5f - 300, sz.height * 0.5f - 175, sz.width * 0.5f + 300, sz.height * 0.5f + 175};
        modal_rect_ = m;
        fill_rrect(m, 10.0f, theme::kCard);
        draw_rrect(m, 10.0f, theme::kBorderStrong);

        draw_app_logo({m.left + 20, m.top + 16, m.left + 116, m.top + 112});
        draw_text(std::wstring(L"FuckWindowsBai v") + kAppVersion, font_title_.ptr, {m.left + 130, m.top + 38, m.right - 60, m.top + 70}, theme::kText);
        draw_text(L"Max Windows Gaming Optimizer", font_small_.ptr, {m.left + 130, m.top + 70, m.right - 60, m.top + 96}, theme::kBtnPrimary);

        D2D1_RECT_F close_r{m.right - 46, m.top + 18, m.right - 16, m.top + 46};
        fill_rrect(close_r, 6.0f, theme::kBg);
        draw_rrect(close_r, 6.0f, theme::kBorder);
        draw_text(L"X", font_badge_.ptr, close_r, theme::kText);
        hits_.push_back({close_r, 12, 0});

        std::wstring about_txt =
            L"Built in native C++20 (Pure Win32 + Direct2D) by leebayouk.\n\n"
            L"Safe Gaming Defaults: Apply All protects TPM, Secure Boot, HVCI/VBS, bcdedit integrity, "
            L"vgc/vgk, EventLog, BFE, Defender, Windows Update, and Microsoft Store.\n\n"
            L"System: " + engine_.system_summary().one_line() + L"\n"
            L"Snapshots: %ProgramData%\\FuckWindowsBai\\snapshots\\\n"
            L"Logs: %ProgramData%\\FuckWindowsBai\\logs\\session.log";
        draw_text(about_txt, font_body_.ptr, {m.left + 22, m.top + 126, m.right - 22, m.bottom - 18}, theme::kMuted);
    }

    rt_->SetTransform(D2D1::Matrix3x2F::Identity());

    // Floating hover tooltip for buttons, toggles, and navigation sections
    if (!modal_open && mouse_dip_.x >= 0.0f && mouse_dip_.y >= 0.0f) {
        std::wstring_view tip;
        for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
            if (!pt_in_rect(mouse_dip_, it->rect)) continue;
            tip = logic::tooltip_for_hit(it->kind, it->param, selected_nav_);
            if (!tip.empty()) break;
        }
        if (!tip.empty()) {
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
                       7.0f, D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.45f));
            fill_rrect(tip_rc, 7.0f, theme::hex(0x161B24, 0.97f));
            draw_rrect(tip_rc, 7.0f, theme::kBorderStrong);
            if (tip_layout) {
                brush_->SetColor(theme::kText);
                rt_->DrawTextLayout({tip_rc.left + 10.0f, tip_rc.top + 7.0f}, tip_layout.ptr, brush_.ptr);
            } else {
                draw_text(std::wstring(tip), font_small_.ptr,
                          {tip_rc.left + 10.0f, tip_rc.top + 7.0f, tip_rc.right - 10.0f, tip_rc.bottom - 7.0f}, theme::kText);
            }
        }
    }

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
