#include "core/pure_logic.hpp"
#include "core/changelog.hpp"

#include <cmath>
#include <iostream>
#include <string>

namespace {
int g_failed = 0;

void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "[FAIL] line " << line << ": " << expr << "\n";
        ++g_failed;
    }
}
#define CHECK(x) check((x), #x, __LINE__)
} // namespace

int main() {
    using namespace maxopt::logic;

    CHECK(is_newer_version(L"1.0.0", L"v1.0.1"));
    CHECK(is_newer_version(L"1.2.9", L"1.3.0"));
    CHECK(is_newer_version(L"1.3.0", L"v2.0.0"));
    CHECK(!is_newer_version(L"1.3.1", L"v1.3.1"));
    CHECK(!is_newer_version(L"1.3.1", L"v1.2.9"));
    CHECK(is_newer_version(L"1.3.1", L"v1.3.10"));

    const std::string gh_json =
        R"({"tag_name": "v1.4.0", "assets": [)"
        R"({"browser_download_url": "https://github.com/leebayouk/FuckWindows/releases/download/v1.4.0/SHA256SUMS.txt"},)"
        R"({"browser_download_url": "https://github.com/leebayouk/FuckWindows/releases/download/v1.4.0/FuckWindows-v1.4.0-win64.zip"}]})";
    CHECK(extract_json_string(gh_json, "tag_name") == "v1.4.0");
    CHECK(find_zip_download_url(gh_json) ==
          "https://github.com/leebayouk/FuckWindows/releases/download/v1.4.0/FuckWindows-v1.4.0-win64.zip");
    CHECK(extract_json_string(R"({"tag_name": null})", "tag_name").empty());
    CHECK(json_escape("a\\b\"c\nd\te") == "a\\\\b\\\"c\\nd\\te");

    std::string raw_val = "C:\\Program Files\\Test\tLine2\nEnd";
    std::string line = "R\tHKLM\tSYSTEM\\Test\tMyVal\t1\tSZ\t0\t" + tsv_escape(raw_val);
    auto parts = split_tsv_line(line);
    CHECK(parts.size() == 8);
    CHECK(parts[0] == "R");
    CHECK(parts[7] == raw_val);

    CHECK(ps_escape_single_quoted(L"C:\\Users\\O'Brien\\App.exe") == L"C:\\Users\\O''Brien\\App.exe");

    CHECK(parse_nonneg_int("0\r\n") == 0);
    CHECK(parse_nonneg_int("  14 \n") == 14);
    CHECK(!parse_nonneg_int("").has_value());
    CHECK(!parse_nonneg_int("WARNING: failed").has_value());
    CHECK(!parse_nonneg_int("-3").has_value());
    CHECK(!parse_nonneg_int("12abc").has_value());

    CHECK(is_protected_service_name(L"vgc"));
    CHECK(is_protected_service_name(L"VGC"));
    CHECK(is_protected_service_name(L"vgk"));
    CHECK(is_protected_service_name(L"WinDefend"));
    CHECK(is_protected_service_name(L"EventLog"));
    CHECK(is_protected_service_name(L"BFE"));
    CHECK(is_protected_service_name(L"GamingServices"));
    CHECK(!is_protected_service_name(L"DiagTrack"));
    CHECK(!is_protected_service_name(L"SysMain"));
    CHECK(!is_protected_service_name(L"WSearch"));

    CHECK(std::fabs(clamp_scroll(0.0f, 1.0f, 48.0f, 300.0f) - 0.0f) < 0.01f);
    CHECK(std::fabs(clamp_scroll(280.0f, -1.0f, 48.0f, 300.0f) - 300.0f) < 0.01f);
    CHECK(!clip_rect_vertical({10, 10, 100, 45}, 50.0f, 600.0f).has_value());
    auto clipped = clip_rect_vertical({10, 40, 100, 80}, 50.0f, 600.0f);
    CHECK(clipped.has_value() && std::fabs(clipped->top - 50.0f) < 0.01f && std::fabs(clipped->bottom - 80.0f) < 0.01f);

    
    // FuckWindowsBai v2.0.0 release URL & semver checks
    const std::string bai_json =
        R"({"tag_name": "v2.0.1", "assets": [)"
        R"({"browser_download_url": "https://github.com/leebayouk/FuckWindowsBai/releases/download/v2.0.1/FuckWindowsBai-v2.0.1-win64.zip"}]})";
    CHECK(is_newer_version(L"2.0.0", L"v2.0.1"));
    CHECK(!is_newer_version(L"2.0.0", L"v1.3.1"));
    CHECK(find_zip_download_url(bai_json) ==
          "https://github.com/leebayouk/FuckWindowsBai/releases/download/v2.0.1/FuckWindowsBai-v2.0.1-win64.zip");

    CHECK(is_newer_version(L"2.0.0", L"v2.0.1"));

    // Safe Startup Manager (Autoruns) filter & StartupApproved binary checks
    CHECK(is_protected_startup_app(L"Riot Vanguard", L"C:\\Program Files\\Riot Vanguard\\vgtray.exe"));
    CHECK(is_protected_startup_app(L"SecurityHealth", L"%windir%\\system32\\SecurityHealthSystray.exe"));
    CHECK(is_protected_startup_app(L"RtkAudUService", L"C:\\Windows\\System32\\RtkAudUService64.exe"));
    CHECK(is_protected_startup_app(L"NvContainer", L"C:\\Program Files\\NVIDIA Corporation\\nvcontainer.exe"));
    CHECK(!is_protected_startup_app(L"Discord", L"C:\\Users\\Admin\\AppData\\Local\\Discord\\Update.exe"));
    CHECK(!is_protected_startup_app(L"OneDrive", L"C:\\Program Files\\Microsoft OneDrive\\OneDrive.exe /background"));
    CHECK(!is_protected_startup_app(L"Spotify", L"C:\\Users\\Admin\\AppData\\Roaming\\Spotify\\Spotify.exe"));

    CHECK(is_safe_startup_service(L"DiagTrack"));
    CHECK(is_safe_startup_service(L"SysMain"));
    CHECK(is_safe_startup_service(L"edgeupdate"));
    CHECK(!is_safe_startup_service(L"vgc"));
    CHECK(!is_safe_startup_service(L"vgk"));
    CHECK(!is_safe_startup_service(L"WinDefend"));
    CHECK(!is_safe_startup_service(L"AudioSrv"));
    CHECK(!is_safe_startup_service(L"UnknownRandomService"));

    const unsigned char sa_enabled[12] = {0x02, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    const unsigned char sa_disabled[12] = {0x03, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8};
    CHECK(!startup_approved_is_disabled(sa_enabled, 12));
    CHECK(startup_approved_is_disabled(sa_disabled, 12));
    CHECK(!startup_approved_is_disabled(nullptr, 0));

    // GPU vendor matching (NVIDIA GTX 1050 Ti / 1650 & AMD RX 580)
    CHECK(is_nvidia_adapter_match(L"NVIDIA", L"pci\\ven_10de&dev_1c82"));
    CHECK(is_nvidia_adapter_match(L"Microsoft", L"PCI\\VEN_10DE&DEV_1F82"));
    CHECK(!is_nvidia_adapter_match(L"Advanced Micro Devices, Inc.", L"pci\\ven_1002&dev_67df"));
    CHECK(is_amd_adapter_match(L"Advanced Micro Devices, Inc.", L"pci\\ven_1002&dev_67df"));
    CHECK(is_amd_adapter_match(L"AMD", L"pci\\ven_1002&dev_67df"));
    CHECK(!is_amd_adapter_match(L"NVIDIA", L"pci\\ven_10de&dev_1c82"));

    // Per-device IRQ affinity mask & core selection
    CHECK(pick_irq_core(1, 0) == 0);
    CHECK(pick_irq_core(8, 0) == 1);
    CHECK(pick_irq_core(8, 1) == 2);
    CHECK(pick_irq_core(8, 7) == 1);
    auto m1 = encode_affinity_mask(1);
    CHECK(m1[0] == 0x02 && m1[1] == 0x00);
    auto m8 = encode_affinity_mask(8);
    CHECK(m8[0] == 0x00 && m8[1] == 0x01);

    // Fastest DNS selector
    std::vector<DnsCandidate> dns_list = {
        {L"Cloudflare", L"1.1.1.1", L"1.0.0.1", 18},
        {L"Google",     L"8.8.8.8", L"8.8.4.4", 11},
        {L"Quad9",      L"9.9.9.9", L"149.112.112.112", -1}
    };
    CHECK(pick_fastest_dns_index(dns_list) == 1);
    std::vector<DnsCandidate> dns_none = {{L"A", L"1.1.1.1", L"1.0.0.1", -1}};
    CHECK(pick_fastest_dns_index(dns_none) == -1);

    // Profile JSON export/import round-trip
    std::vector<std::string> prof_in = {"power_plan", "msi_mode", "nvidia_gpu_tune", "dns_benchmark_switch"};
    auto prof_json = serialize_profile_json(prof_in);
    auto prof_out = parse_profile_json(prof_json);
    CHECK(prof_out.size() == 4);
    CHECK(prof_out[0] == "power_plan" && prof_out[3] == "dns_benchmark_switch");
    CHECK(parse_profile_json("{}").empty());

    // v2.1.0 semver check
    CHECK(is_newer_version(L"2.0.1", L"v2.1.0"));

    // AppX protection, search/filter pills, BCD parser
    CHECK(is_protected_appx_package(L"Microsoft.WindowsStore"));
    CHECK(is_protected_appx_package(L"Microsoft.VCLibs.140.00.UWPDesktop"));
    CHECK(is_protected_appx_package(L"Microsoft.GamingServices"));
    CHECK(!is_protected_appx_package(L"Clipchamp.Clipchamp"));
    CHECK(!is_protected_appx_package(L"Microsoft.BingWeather"));


    CHECK(matches_tweak_filter(L"NVIDIA GeForce Latency", L"P-State lock", L"nvidia", 0, 0, false));
    CHECK(!matches_tweak_filter(L"NVIDIA GeForce Latency", L"P-State lock", L"amd", 0, 0, false));
    CHECK(matches_tweak_filter(L"Defender Remover", L"Optional", L"", 4, 0, true));
    CHECK(!matches_tweak_filter(L"Power Plan", L"Safe", L"", 4, 0, false));

    CHECK(parse_bcd_disabledynamictick_yes("identifier {current}\ndisabledynamictick Yes\n"));
    CHECK(!parse_bcd_disabledynamictick_yes("identifier {current}\ndisabledynamictick No\n"));
    CHECK(!parse_bcd_disabledynamictick_yes("identifier {current}\n"));
    CHECK(is_newer_version(L"2.1.0", L"v2.2.0"));

    // Memory compression RAM safety guard & dashboard progress ratio
    CHECK(!is_ram_safe_for_no_compression(8192));
    CHECK(!is_ram_safe_for_no_compression(16384));
    CHECK(is_ram_safe_for_no_compression(32768));
    CHECK(std::fabs(compute_progress_ratio(0, 0) - 0.0f) < 0.001f);
    CHECK(std::fabs(compute_progress_ratio(15, 30) - 0.5f) < 0.001f);
    CHECK(std::fabs(compute_progress_ratio(40, 30) - 1.0f) < 0.001f);
    CHECK(is_newer_version(L"2.2.0", L"v2.3.0"));

    // GPU vendor visibility filtering (NVIDIA-only vs AMD-only vs Hybrid vs Intel-only)
    CHECK(should_show_gpu_tweak(0, false, false));
    CHECK(should_show_gpu_tweak(1, true, false));
    CHECK(!should_show_gpu_tweak(2, true, false));
    CHECK(!should_show_gpu_tweak(1, false, true));
    CHECK(should_show_gpu_tweak(2, false, true));
    CHECK(should_show_gpu_tweak(1, true, true));
    CHECK(should_show_gpu_tweak(2, true, true));
    CHECK(!should_show_gpu_tweak(1, false, false));

    // Per-user service instance prefix matching (_xxxxx)
    CHECK(matches_per_user_service_instance(L"CDPUserSvc", L"CDPUserSvc"));
    CHECK(matches_per_user_service_instance(L"CDPUserSvc_4a9f2", L"CDPUserSvc"));
    CHECK(!matches_per_user_service_instance(L"CDPUserSvcExtra", L"CDPUserSvc"));
    CHECK(is_newer_version(L"2.3.0", L"v2.4.0"));

    // What's New changelog (3 recent updates in strict descending semver order)
    auto notes = recent_changelog(3);
    CHECK(notes.size() == 3);
    CHECK(recent_changelog(2).size() == 2);
    CHECK(recent_changelog(0).empty());
    CHECK(is_newer_version(notes[1].version, notes[0].version));
    CHECK(is_newer_version(notes[2].version, notes[1].version));
    bool all_nonempty = true;
    for (const auto& n : notes) {
        if (n.version.empty() || n.headline.empty()) all_nonempty = false;
        for (const auto& h : n.highlights) {
            if (h.empty()) all_nonempty = false;
        }
    }
    CHECK(all_nonempty);
    CHECK(notes[0].version == L"v4.1.0");
    CHECK(notes[2].version == L"v3.9.7");

    // Service Access Denied fallback & scrollable '?' modal clamp tests
    CHECK(is_access_denied_code(5UL));
    CHECK(!is_access_denied_code(0UL));
    CHECK(!is_access_denied_code(1060UL));
    CHECK(should_attempt_registry_fallback(5UL));
    CHECK(should_attempt_registry_fallback(1051UL));
    CHECK(should_attempt_registry_fallback(1052UL));
    CHECK(!should_attempt_registry_fallback(1060UL));
    CHECK(std::fabs(clamp_modal_scroll(0.0f, 1.0f, 40.0f, 600.0f, 400.0f) - 0.0f) < 0.01f);
    CHECK(std::fabs(clamp_modal_scroll(180.0f, -1.0f, 40.0f, 600.0f, 400.0f) - 200.0f) < 0.01f);
    CHECK(std::fabs(clamp_modal_scroll(50.0f, -1.0f, 40.0f, 300.0f, 400.0f) - 0.0f) < 0.01f);

    // 4-tab categorized navigation sub-tab mapping & Ctrl+1..4 shortcut helpers
    CHECK(map_nav_to_category(0, 0) == 0);
    CHECK(map_nav_to_category(0, 3) == 3);
    CHECK(map_nav_to_category(0, 4) == -1);
    CHECK(map_nav_to_category(1, 0) == 4);
    CHECK(map_nav_to_category(1, 2) == 6);
    CHECK(map_nav_to_category(2, 0) == -1);
    CHECK(map_nav_to_category(3, 0) == -1);
    CHECK(map_ctrl_digit_to_nav('1', 4) == 0);
    CHECK(map_ctrl_digit_to_nav('4', 4) == 3);
    CHECK(map_ctrl_digit_to_nav('5', 4) == -1);

    // Daily Apps sub-tab routing (under Debloat = nav 1) + Discord JSON, Spotify prefs, Riot YAML & Epic INI patchers
    CHECK(map_nav_to_category(1, 3) == 7);
    CHECK(map_nav_to_category(1, 4) == -1);

    std::string disc = R"({"IS_MAXIMIZED": true, "enableHardwareAcceleration": true})";
    CHECK(read_json_bool_field(disc, "enableHardwareAcceleration") == true);
    disc = patch_json_bool_field(disc, "enableHardwareAcceleration", false);
    disc = patch_json_bool_field(disc, "MINIMIZE_TO_TRAY", false);
    disc = patch_json_bool_field(disc, "OPEN_ON_STARTUP", false);
    CHECK(read_json_bool_field(disc, "enableHardwareAcceleration") == false);
    CHECK(read_json_bool_field(disc, "MINIMIZE_TO_TRAY") == false);
    CHECK(read_json_bool_field(disc, "OPEN_ON_STARTUP") == false);
    CHECK(read_json_bool_field(disc, "IS_MAXIMIZED") == true);

    std::string spot = "audio.volume=80\nui.hardware_acceleration=true\n";
    CHECK(read_kv_line(spot, "ui.hardware_acceleration", '=') == "true");
    spot = patch_kv_line(spot, "ui.hardware_acceleration", "false", '=', false);
    spot = patch_kv_line(spot, "app.autostart-mode", "\"off\"", '=', false);
    CHECK(read_kv_line(spot, "ui.hardware_acceleration", '=') == "false");
    CHECK(read_kv_line(spot, "app.autostart-mode", '=') == "\"off\"");
    CHECK(read_kv_line(spot, "audio.volume", '=') == "80");

    std::string riot = "globals:\n  close-action: minimize\n";
    riot = patch_kv_line(riot, "close-action", "exit", ':', true);
    CHECK(read_kv_line(riot, "close-action", ':') == "exit");

    std::string epic = "[Launcher]\nbMinimizeToSystemTray=True\n";
    epic = patch_kv_line(epic, "bMinimizeToSystemTray", "False", '=', false);
    epic = patch_kv_line(epic, "bRunAtStartup", "False", '=', false);
    CHECK(read_kv_line(epic, "bMinimizeToSystemTray", '=') == "False");
    CHECK(read_kv_line(epic, "bRunAtStartup", '=') == "False");

    CHECK(is_newer_version(L"2.4.0", L"v2.5.0"));

    // Hover tooltip text lookup & viewport edge clamping
    CHECK(!tooltip_for_hit(1, 2, 0).empty());  // Debloat nav tab
    CHECK(!tooltip_for_hit(39, 3, 1).empty()); // Daily Apps sub-tab
    CHECK(tooltip_for_hit(999, 0, 0).empty());
    auto tr_ok = compute_tooltip_rect(100.0f, 100.0f, 200.0f, 50.0f, 1280.0f, 800.0f);
    CHECK(tr_ok.left >= 10.0f && tr_ok.right <= 1270.0f);
    auto tr_edge = compute_tooltip_rect(1250.0f, 780.0f, 200.0f, 50.0f, 1280.0f, 800.0f);
    CHECK(tr_edge.right <= 1270.0f && tr_edge.bottom <= 790.0f && tr_edge.left >= 10.0f);

    // Snip & Sketch (Win+Shift+S) & Clipboard History protection checks
    CHECK(is_protected_service_name(L"CaptureService"));
    CHECK(is_protected_service_name(L"CaptureService_4a9f2"));
    CHECK(is_protected_service_name(L"cbdhsvc"));
    CHECK(is_protected_service_name(L"cbdhsvc_4a9f2"));

    // Troubleshooter sub-tab & repair button tooltips
    CHECK(!tooltip_for_hit(39, 3, 2).empty()); // Troubleshooter sub-tab
    CHECK(!tooltip_for_hit(43, 0, 3).empty()); // Run Fix button
    CHECK(!tooltip_for_hit(44, 0, 3).empty()); // Open System Restore button

    CHECK(is_newer_version(L"2.5.0", L"v2.5.1"));

    CHECK(is_newer_version(L"2.5.1", L"v2.5.2"));

    // Animated toast notification easing & lifecycle
    auto t0 = compute_toast_state(0ULL, 4500ULL);
    CHECK(t0.visible && t0.slide_offset > 20.0f && t0.remaining_ratio > 0.99f);
    auto tmid = compute_toast_state(1000ULL, 4500ULL);
    CHECK(tmid.visible && std::fabs(tmid.alpha - 1.0f) < 0.01f && std::fabs(tmid.slide_offset) < 0.01f);
    auto tout = compute_toast_state(4400ULL, 4500ULL);
    CHECK(tout.visible && tout.alpha < 0.5f && tout.remaining_ratio < 0.05f);
    auto tdone = compute_toast_state(4500ULL, 4500ULL);
    CHECK(!tdone.visible);
    CHECK(!tooltip_for_hit(45, 0, 0).empty()); // Toast dismiss tooltip

    // GitHub /releases/latest redirect tag parser & toast error/warning classifier
    CHECK(extract_tag_from_redirect_location(L"https://github.com/leebayouk/FuckWindowsBai/releases/tag/v2.5.2") == L"v2.5.2");
    CHECK(extract_tag_from_redirect_location(L"/leebayouk/FuckWindowsBai/releases/tag/v3.0.0?ref=1") == L"v3.0.0");
    CHECK(extract_tag_from_redirect_location(L"https://github.com/leebayouk/FuckWindowsBai/releases").empty());
    CHECK(classify_toast_kind(L"GitHub API returned HTTP 403") == 3);
    CHECK(classify_toast_kind(L"Update check failed: GitHub API rate limit (HTTP 403)") == 3);
    CHECK(classify_toast_kind(L"Applied tweaks - reboot required") == 2);
    CHECK(classify_toast_kind(L"Up to date (v2.5.2)") == 1);

    // Regression tests: service start type labels (Boot/System drivers), reverse z-order hit testing, v2.5.3 semver
    CHECK(service_start_type_label(0UL) == L"Boot");
    CHECK(service_start_type_label(1UL) == L"System");
    CHECK(service_start_type_label(2UL) == L"Automatic");
    CHECK(service_start_type_label(3UL) == L"Manual");
    CHECK(service_start_type_label(4UL) == L"Disabled");
    CHECK(service_start_type_label(99UL) == L"Unknown");
    std::vector<RectF> zrects = {
        {10.0f, 10.0f, 260.0f, 40.0f},  // Search box (drawn first)
        {238.0f, 14.0f, 256.0f, 36.0f}  // Clear 'x' button (drawn on top)
    };
    CHECK(find_topmost_hit_index(zrects, 245.0f, 25.0f) == 1);
    CHECK(find_topmost_hit_index(zrects, 100.0f, 25.0f) == 0);
    CHECK(find_topmost_hit_index(zrects, 500.0f, 25.0f) == -1);
    CHECK(is_newer_version(L"2.5.2", L"v2.5.3"));
    CHECK(is_newer_version(L"2.5.3", L"v2.5.4"));

    // Vanguard VAN -81 dependency protection checks (Windows Time & WMI)
    CHECK(is_protected_service_name(L"W32Time"));
    CHECK(is_protected_service_name(L"Winmgmt"));

    CHECK(is_newer_version(L"2.5.4", L"v2.5.5"));

    // Frame-rate-independent exponential smoothing & physical pixel snapping
    float s1 = exp_smooth(0.0f, 100.0f, 20.0f, 0.016f, 0.25f);
    CHECK(s1 > 20.0f && s1 < 35.0f);
    CHECK(std::fabs(exp_smooth(99.8f, 100.0f, 20.0f, 0.016f, 0.25f) - 100.0f) < 0.001f);
    CHECK(std::fabs(exp_smooth(0.0f, 100.0f, 20.0f, 0.0f, 0.25f) - 0.0f) < 0.001f);
    CHECK(std::fabs(snap_px(10.3f, 96.0f) - 10.0f) < 0.001f);
    CHECK(std::fabs(snap_px(10.3f, 192.0f) - 10.5f) < 0.001f);

    // Smooth hover color interpolation
    CHECK(std::fabs(lerp_float(0.0f, 1.0f, 0.5f) - 0.5f) < 0.001f);
    CHECK(std::fabs(lerp_float(10.0f, 20.0f, -0.5f) - 10.0f) < 0.001f);
    CHECK(std::fabs(lerp_float(10.0f, 20.0f, 1.5f) - 20.0f) < 0.001f);

    // Upgrade #1: Tweak Drift Detector
    std::vector<std::string> base_ids = {"power_plan", "msi_mode", "telemetry_services"};
    std::vector<std::pair<std::string, bool>> live_st = {
        {"power_plan", true}, {"msi_mode", false}, {"telemetry_services", false}
    };
    auto drifted = compute_drifted_tweak_ids(base_ids, live_st);
    CHECK(drifted.size() == 2 && drifted[0] == "msi_mode" && drifted[1] == "telemetry_services");
    CHECK(compute_drifted_tweak_ids({"power_plan"}, live_st).empty());

    // Upgrade #2: Live Timer Resolution formatter
    CHECK(format_timer_ms(5000UL) == L"0.50 ms");
    CHECK(format_timer_ms(156250UL) == L"15.63 ms");
    CHECK(format_timer_ms(0UL) == L"N/A");

    // Upgrade #5: Keyboard list navigation & tooltips 46/47
    std::vector<int> vis = {10, 12, 15};
    CHECK(step_list_selection(vis, -1, 1) == 10);
    CHECK(step_list_selection(vis, 10, 1) == 12);
    CHECK(step_list_selection(vis, 12, -1) == 10);
    CHECK(!tooltip_for_hit(46, 0, 3).empty() && !tooltip_for_hit(47, 0, 2).empty());

    CHECK(!tooltip_for_hit(48, 0, 0).empty());

    CHECK(is_newer_version(L"2.5.5", L"v2.6.0"));

    // Slim draggable scrollbar math
    CHECK(std::fabs(compute_scroll_from_thumb_y(10.0f, 0.0f, 10.0f, 200.0f, 40.0f, 800.0f) - 0.0f) < 0.01f);
    CHECK(std::fabs(compute_scroll_from_thumb_y(90.0f, 0.0f, 10.0f, 200.0f, 40.0f, 800.0f) - 400.0f) < 0.01f);
    CHECK(std::fabs(compute_scroll_from_thumb_y(170.0f, 0.0f, 10.0f, 200.0f, 40.0f, 800.0f) - 800.0f) < 0.01f);
    CHECK(std::fabs(compute_scroll_from_thumb_y(999.0f, 0.0f, 10.0f, 200.0f, 40.0f, 800.0f) - 800.0f) < 0.01f);

    CHECK(is_newer_version(L"2.6.0", L"v2.7.0"));

    // Hardware-Aware Smart Preset rules
    CHECK(should_skip_tweak_for_hardware(L"power_plan", true, false));
    CHECK(should_skip_tweak_for_hardware(L"cpu_deep_idle", true, false));
    CHECK(!should_skip_tweak_for_hardware(L"power_plan", false, false));
    CHECK(should_skip_tweak_for_hardware(L"mem_compression", false, true));
    CHECK(!should_skip_tweak_for_hardware(L"mem_compression", false, false));

    // Top Background RAM Inspector protection checks
    CHECK(is_protected_process_for_kill(L"vgc.exe"));
    CHECK(is_protected_process_for_kill(L"explorer.exe"));
    CHECK(is_protected_process_for_kill(L"FuckWindowsBai.exe"));
    CHECK(!is_protected_process_for_kill(L"chrome.exe"));

    // Live Ping & Jitter Monitor statistics
    auto ps1 = compute_ping_stats({20, 24, 22, 26});
    CHECK(ps1.sent == 4 && ps1.received == 4 && ps1.min_ms == 20 && ps1.max_ms == 26 && ps1.avg_ms == 23 && ps1.loss_pct == 0);
    CHECK(std::fabs(ps1.jitter_ms - (10.0 / 3.0)) < 0.01);
    auto ps2 = compute_ping_stats({30, -1, 34, -1});
    CHECK(ps2.received == 2 && ps2.loss_pct == 50 && ps2.avg_ms == 32);

    // Accent Color Preset JSON round-trip & clamping
    CHECK(parse_accent_preset_json(serialize_accent_preset_json(1)) == 1);
    CHECK(parse_accent_preset_json(serialize_accent_preset_json(3)) == 3);
    CHECK(parse_accent_preset_json(serialize_accent_preset_json(99)) == 3);

    // Monitor sub-tab (4) & tooltips (55..63) + removed booster/tray tooltips are empty
    CHECK(!tooltip_for_hit(39, 4, 2).empty());
    CHECK(tooltip_for_hit(30, 0, 0).empty() && tooltip_for_hit(31, 0, 0).empty() && tooltip_for_hit(32, 0, 0).empty());
    CHECK(!tooltip_for_hit(55, 0, 3).empty() && !tooltip_for_hit(57, 0, 2).empty() && !tooltip_for_hit(63, 0, 2).empty());

    CHECK(is_newer_version(L"2.7.0", L"v2.8.0"));
    CHECK(is_newer_version(L"2.8.0", L"v2.9.0"));
    CHECK(is_newer_version(L"2.9.0", L"v2.9.1"));
    CHECK(is_newer_version(L"2.9.1", L"v2.9.2"));
    CHECK(is_newer_version(L"2.9.2", L"v2.9.3"));
    CHECK(is_newer_version(L"2.9.3", L"v3.0.0"));

    // Headless --reapply-drifted CLI flag parser & UI settings auto-reapply round-trip
    CHECK(has_cli_flag(L"--reapply-drifted", L"--reapply-drifted"));
    CHECK(has_cli_flag(L"  --REAPPLY-DRIFTED  ", L"--reapply-drifted"));
    CHECK(has_cli_flag(L"\"--reapply-drifted\" --other", L"--reapply-drifted"));
    CHECK(!has_cli_flag(L"--reapply-drifted-extra", L"--reapply-drifted"));
    CHECK(!has_cli_flag(L"", L"--reapply-drifted"));

    std::string ui_json_on = serialize_ui_settings_json(2, true);
    CHECK(parse_accent_preset_json(ui_json_on) == 2 && parse_auto_reapply_json(ui_json_on));
    std::string ui_json_off = serialize_ui_settings_json(1, false);
    CHECK(parse_accent_preset_json(ui_json_off) == 1 && !parse_auto_reapply_json(ui_json_off));
    CHECK(!tooltip_for_hit(64, 0, 3).empty() && !tooltip_for_hit(65, 0, 3).empty());

    // Settings -> Devices protected service guards (v3.0.1)
    CHECK(is_protected_service_name(L"CDPSvc"));
    CHECK(is_protected_service_name(L"DeviceAssociationService"));
    CHECK(is_protected_service_name(L"DsmSvc"));
    CHECK(is_protected_service_name(L"DevicesFlowUserSvc"));
    CHECK(is_protected_service_name(L"DevicesFlowUserSvc_4a9f2"));
    CHECK(is_protected_service_name(L"CDPUserSvc_4a9f2"));
    CHECK(is_protected_service_name(L"ConsentUxUserSvc_4a9f2"));
    CHECK(is_newer_version(L"3.0.0", L"v3.0.1"));

    // Scheduled Task SYSTEM fallback path & schtasks.exe argument builder (v3.0.2)
    CHECK(join_task_path(L"\\Microsoft\\Windows\\UpdateOrchestrator", L"Report policies") == L"\\Microsoft\\Windows\\UpdateOrchestrator\\Report policies");
    CHECK(join_task_path(L"\\", L"MyTask") == L"\\MyTask");
    CHECK(join_task_path(L"\\Microsoft\\Windows\\UpdateOrchestrator\\", L"USO_UxBroker") == L"\\Microsoft\\Windows\\UpdateOrchestrator\\USO_UxBroker");
    CHECK(build_schtasks_toggle_args(L"\\Microsoft\\Windows\\UpdateOrchestrator", L"Report policies", false) ==
          L"/Change /TN \"\\Microsoft\\Windows\\UpdateOrchestrator\\Report policies\" /Disable");
    CHECK(build_schtasks_toggle_args(L"\\Microsoft\\Windows\\UpdateOrchestrator", L"Report policies", true) ==
          L"/Change /TN \"\\Microsoft\\Windows\\UpdateOrchestrator\\Report policies\" /Enable");
    CHECK(is_newer_version(L"3.0.1", L"v3.0.2"));

    // UI animation & tactile completion math (v3.1.0)
    CHECK(std::fabs(ease_out_cubic(0.0f) - 0.0f) < 0.001f);
    CHECK(std::fabs(ease_out_cubic(1.0f) - 1.0f) < 0.001f);
    CHECK(ease_out_cubic(0.5f) > 0.8f);
    CHECK(std::fabs(compute_view_transition_offset(0.0f, 10.0f) - 10.0f) < 0.001f);
    CHECK(std::fabs(compute_view_transition_offset(1.0f, 10.0f) - 0.0f) < 0.001f);
    auto sw_mid = compute_completion_sweep(350.0, 1100.0);
    CHECK(sw_mid.active && sw_mid.sweep_pos > 0.5f && sw_mid.sweep_alpha > 0.0f && sw_mid.border_alpha > 0.0f);
    CHECK(!compute_completion_sweep(1200.0, 1100.0).active);
    auto ck_early = compute_checkmark_segments(0.2f);
    CHECK(ck_early.leg1 > 0.0f && ck_early.leg2 == 0.0f);
    auto ck_late = compute_checkmark_segments(0.8f);
    CHECK(ck_late.leg1 == 1.0f && ck_late.leg2 > 0.5f);
    auto cp_mid = compute_click_pulse(100.0, 260.0);
    CHECK(cp_mid.active && cp_mid.expand_px > 0.0f && cp_mid.alpha > 0.0f);
    CHECK(!compute_click_pulse(300.0, 260.0).active);
    CHECK(is_newer_version(L"3.0.2", L"v3.1.0"));

    // Newbie-friendly Quick Start, Simple/Advanced mode, Balanced preset & Troubleshooter filter (v3.2.0)
    CHECK(should_skip_tweak_for_balanced_preset(L"net_rsc_lso"));
    CHECK(should_skip_tweak_for_balanced_preset(L"mem_compression_off"));
    CHECK(should_skip_tweak_for_balanced_preset(L"amd_driver_latency"));
    CHECK(!should_skip_tweak_for_balanced_preset(L"power_plan"));
    CHECK(should_skip_tweak_for_hardware(L"mem_compression_off", false, true));
    CHECK(tweak_impact_tag(2, L"dns_benchmark_switch") == L"Lower Ping");
    CHECK(tweak_impact_tag(3, L"standby_purge") == L"Saves RAM");
    CHECK(!subtab_plain_summary(0, 2).empty() && !subtab_plain_summary(1, 1).empty());
    CHECK(repair_category_for_id(L"fix_vanguard_anticheat") == 1);
    CHECK(repair_category_for_id(L"fix_network") == 2);
    CHECK(repair_category_for_id(L"fix_settings_devices") == 3);
    CHECK(repair_category_for_id(L"fix_gpu_display") == 4);
    CHECK(matches_repair_filter(L"fix_network", L"Fix Internet", L"slow download", L"reset", 2, L"download"));
    CHECK(!matches_repair_filter(L"fix_network", L"Fix Internet", L"slow download", L"reset", 1, L"download"));
    std::string adv_json = serialize_ui_settings_json(1, true, true);
    CHECK(parse_accent_preset_json(adv_json) == 1 && parse_auto_reapply_json(adv_json) && parse_advanced_mode_json(adv_json));
    CHECK(!tooltip_for_hit(1, 4, 4).empty() && !tooltip_for_hit(66, 0, 4).empty() && !tooltip_for_hit(70, 0, 2).empty());
    CHECK(is_newer_version(L"3.1.0", L"v3.2.0"));

    // DirectXUserGlobalSettings semicolon key=value helpers & new v3.3.0 tweaks
    std::wstring dx_s = L"AutoHDREnable=0;SwapEffectUpgradeEnable=0;";
    CHECK(read_semicolon_kv(dx_s, L"AutoHDREnable") == L"0");
    CHECK(read_semicolon_kv(dx_s, L"SwapEffectUpgradeEnable") == L"0");
    CHECK(!read_semicolon_kv(dx_s, L"VRROptimizeEnable").has_value());
    dx_s = patch_semicolon_kv(dx_s, L"SwapEffectUpgradeEnable", L"1");
    dx_s = patch_semicolon_kv(dx_s, L"VRROptimizeEnable", L"1");
    CHECK(read_semicolon_kv(dx_s, L"AutoHDREnable") == L"0");
    CHECK(read_semicolon_kv(dx_s, L"SwapEffectUpgradeEnable") == L"1");
    CHECK(read_semicolon_kv(dx_s, L"VRROptimizeEnable") == L"1");
    CHECK(!should_skip_tweak_for_balanced_preset(L"dx_windowed_vrr"));
    CHECK(!should_skip_tweak_for_balanced_preset(L"net_tcp_bbr_cubic"));
    CHECK(is_newer_version(L"3.2.0", L"v3.3.0"));

    // Drift trackability fix, safe Home card presets & v3.4.0 minimalist UI tests
    CHECK(!is_drift_trackable_tweak("standby_purge"));
    CHECK(!is_drift_trackable_tweak("net_stack_reset"));
    CHECK(!is_drift_trackable_tweak("temp_shader_cleanup"));
    CHECK(!is_drift_trackable_tweak("daily_app_cache_clean"));
    CHECK(is_drift_trackable_tweak("power_plan"));
    {
        std::vector<std::string> base = {"standby_purge", "temp_shader_cleanup", "power_plan"};
        std::vector<std::pair<std::string, bool>> live = {{"standby_purge", false}, {"temp_shader_cleanup", false}, {"power_plan", true}};
        CHECK(compute_drifted_tweak_ids(base, live).empty());
    }
    CHECK(is_safe_game_boost_tweak(L"power_plan") && is_safe_game_boost_tweak(L"dx_windowed_vrr"));
    CHECK(!is_safe_game_boost_tweak(L"mem_compression_off"));
    CHECK(is_safe_lag_reduction_tweak(L"net_tcp_bbr_cubic") && is_safe_lag_reduction_tweak(L"dns_benchmark_switch"));
    CHECK(!is_safe_lag_reduction_tweak(L"net_rsc_lso"));
    CHECK(!tooltip_for_hit(1, 5, 5).empty() && !tooltip_for_hit(73, 0, 4).empty() &&
          !tooltip_for_hit(74, 0, 4).empty() && !tooltip_for_hit(75, 0, 4).empty());
    CHECK(is_newer_version(L"3.3.0", L"v3.4.0"));

    // Spring physics, quintic/back easing, staggered entrance & v3.5.0 tweaks
    CHECK(ease_out_quint(0.0f) == 0.0f && ease_out_quint(1.0f) == 1.0f);
    CHECK(ease_out_quint(0.5f) > 0.9f);
    CHECK(ease_out_back(0.0f) == 0.0f && std::fabs(ease_out_back(1.0f) - 1.0f) < 0.001f);
    CHECK(ease_out_back(0.75f) > 1.0f);
    {
        SpringState sp{0.0f, 0.0f};
        bool running = true;
        for (int step = 0; step < 120 && running; ++step) {
            running = spring_step(sp, 100.0f, 340.0f, 29.0f, 0.016f, 0.15f);
        }
        CHECK(!running && sp.value == 100.0f && sp.velocity == 0.0f);
    }
    CHECK(compute_staggered_entrance(0.0f, 0, 14.0f) == 14.0f);
    CHECK(compute_staggered_entrance(1.0f, 3, 14.0f) == 0.0f);
    CHECK(compute_staggered_entrance(0.25f, 3, 14.0f) > compute_staggered_entrance(0.25f, 0, 14.0f));
    CHECK(!should_skip_tweak_for_balanced_preset(L"bg_apps_off"));
    CHECK(!should_skip_tweak_for_balanced_preset(L"fast_startup_off"));
    CHECK(is_newer_version(L"3.4.0", L"v3.5.0"));
    CHECK(is_newer_version(L"3.5.0", L"v3.6.0"));

    // v3.7.0: Steam VDF, Epic manifest, GPU pref preservation, drive space, anti-cheat warnings, CLI & tooltips 76..81
    {
        std::string vdf = "\"libraryfolders\" { \"0\" { \"path\" \"C:\\\\Program Files (x86)\\\\Steam\" } \"1\" { \"path\" \"D:\\\\SteamLibrary\" } }";
        auto paths = parse_steam_library_paths_vdf(vdf);
        CHECK(paths.size() == 2);
        CHECK(paths[0] == "C:\\Program Files (x86)\\Steam");
        CHECK(paths[1] == "D:\\SteamLibrary");
    }
    {
        std::string epic = R"({"DisplayName":"Rocket League","InstallLocation":"D:\\Epic\\RocketLeague","LaunchExecutable":"Binaries\\Win64\\RocketLeague.exe"})";
        auto info = parse_epic_manifest_info(epic);
        CHECK(info.display_name == "Rocket League");
        CHECK(info.install_location == "D:\\Epic\\RocketLeague");
        CHECK(info.launch_executable == "Binaries\\Win64\\RocketLeague.exe");
    }
    {
        std::wstring pref = build_user_gpu_pref_value(L"AutoHDREnable=1;", true);
        CHECK(has_high_perf_gpu_pref(pref));
        CHECK(contains_ci_wide(pref, L"AutoHDREnable=1"));
        std::wstring cleared = build_user_gpu_pref_value(pref, false);
        CHECK(!has_high_perf_gpu_pref(cleared));
        CHECK(contains_ci_wide(cleared, L"AutoHDREnable=1"));
        CHECK(build_user_gpu_pref_value(L"GpuPreference=2;", false).empty());
    }
    CHECK(compute_drive_free_pct(10ULL, 100ULL) == 10);
    CHECK(is_game_drive_low_space(14ULL, 100ULL));
    CHECK(!is_game_drive_low_space(15ULL, 100ULL));
    CHECK(!anti_cheat_conflict_warning(L"vbs_hvci_off", true, false, false).empty());
    CHECK(!anti_cheat_conflict_warning(L"bcd_dynamic_tick", false, true, false).empty());
    CHECK(anti_cheat_conflict_warning(L"power_plan", true, true, true).empty());
    CHECK(anti_cheat_conflict_warning(L"vbs_hvci_off", false, false, false).empty());
    CHECK(has_cli_flag(L"--balanced --clean", L"--balanced") && has_cli_flag(L"--balanced --clean", L"--clean"));
    CHECK(has_cli_flag(L"--reapply", L"--reapply"));
    CHECK(!tooltip_for_hit(39, 5, 2).empty());
    CHECK(!tooltip_for_hit(76, 0, 4).empty() && !tooltip_for_hit(77, 0, 4).empty() &&
          !tooltip_for_hit(78, 0, 5).empty() && !tooltip_for_hit(79, 0, 2).empty() &&
          !tooltip_for_hit(80, 0, 2).empty() && !tooltip_for_hit(81, 0, 2).empty());
    CHECK(is_newer_version(L"3.6.0", L"v3.7.0"));

    // v3.8.0: Full UI settings JSON, window geometry clamping, sparkline normalization,
    // Command Palette scoring, batch progress formatting & tooltips 82..87
    {
        UiSettingsData s;
        s.accent_preset = 2;
        s.auto_reapply_on_launch = true;
        s.advanced_mode = true;
        s.mica_backdrop = true;
        s.reduced_motion = true;
        s.has_reduced_motion = true;
        s.win_x = 120;
        s.win_y = 80;
        s.win_w = 1360;
        s.win_h = 840;
        s.win_maximized = true;
        std::string dumped = serialize_ui_settings_full_json(s);
        auto parsed = parse_ui_settings_full_json(dumped);
        CHECK(parsed.accent_preset == 2);
        CHECK(parsed.auto_reapply_on_launch && parsed.advanced_mode);
        CHECK(parsed.mica_backdrop && parsed.reduced_motion && parsed.has_reduced_motion);
        CHECK(parsed.win_x == 120 && parsed.win_y == 80 && parsed.win_w == 1360 && parsed.win_h == 840 && parsed.win_maximized);
    }
    {
        // Off-screen or oversized saved window rect clamps safely inside current work area
        auto c1 = clamp_window_rect(5000, 4000, 3000, 2000, 0, 0, 1920, 1040, 1000, 620);
        CHECK(c1.w == 1920 && c1.h == 1040 && c1.x == 0 && c1.y == 0);
        auto c2 = clamp_window_rect(-32000, -32000, 0, 0, 0, 0, 1920, 1040, 1000, 620);
        CHECK(c2.w == 1280 && c2.h == 800 && c2.x == 320 && c2.y == 120);
    }
    {
        auto norm = normalize_sparkline_samples({10.0f, 30.0f, 50.0f}, 0.0f, 10.0f);
        CHECK(norm.size() == 3);
        CHECK(std::fabs(norm[0] - 0.2f) < 0.01f && std::fabs(norm[2] - 1.0f) < 0.01f);
        CHECK(normalize_sparkline_samples({}).empty());
    }
    CHECK(score_command_match(L"power", L"Power Plan Ultimate", L"CPU") == 100);
    CHECK(score_command_match(L"ultimate", L"Power Plan Ultimate", L"CPU") == 80);
    CHECK(score_command_match(L"cpu", L"Power Plan Ultimate", L"CPU boost") == 35);
    CHECK(score_command_match(L"zzz", L"Power Plan Ultimate", L"CPU boost") == 0);
    CHECK(format_batch_progress_label(12, 38, L"Power Plan") == L"12/38 - Power Plan");
    CHECK(format_batch_progress_label(3, 10, L"Very Long Optimization Module Name Beyond Limit").size() <= 46);
    CHECK(!tooltip_for_hit(82, 0, 0).empty() && !tooltip_for_hit(83, 0, 5).empty() &&
          !tooltip_for_hit(84, 0, 5).empty() && !tooltip_for_hit(85, 0, 4).empty() &&
          !tooltip_for_hit(86, 0, 4).empty() && !tooltip_for_hit(87, 0, 4).empty());
    CHECK(is_newer_version(L"3.7.0", L"v3.8.0"));

    // v3.8.2: AMD FSR 3 Frame Generation protection & dedicated Spider-Man/DX12 repair category
    CHECK(should_skip_tweak_for_balanced_preset(L"amd_gpu"));
    CHECK(repair_category_for_id(L"fix_dx12_framegen_amd") == 1);
    CHECK(matches_repair_filter(L"fix_dx12_framegen_amd", L"Fix Spider-Man / DX12 Frame Generation", L"FSR 3 RX 580", L"Anti-Lag", 1, L"spider-man"));
    CHECK(is_newer_version(L"3.8.1", L"v3.8.2"));

    // v3.8.3: Services, Process Strip, Memory & HDD safety guards
    CHECK(should_skip_tweak_for_balanced_preset(L"custom_os_proc_strip"));
    CHECK(should_skip_tweak_for_balanced_preset(L"svchost_split"));
    CHECK(should_skip_tweak_for_balanced_preset(L"svc_wsearch"));
    CHECK(should_skip_tweak_for_hardware(L"kernel_io", false, true, true));
    CHECK(should_skip_tweak_for_hardware(L"svc_sysmain", false, false, false));
    CHECK(should_skip_tweak_for_hardware(L"storage_nvme_io", false, false, false));
    CHECK(!should_skip_tweak_for_hardware(L"svc_sysmain", false, false, true));
    CHECK(is_newer_version(L"3.8.2", L"v3.8.3"));

    // v3.8.4: IRQ affinity excluded from Balanced Preset & version bump
    CHECK(should_skip_tweak_for_balanced_preset(L"irq_cpu_affinity"));
    CHECK(is_newer_version(L"3.8.3", L"v3.8.4"));

    // v3.8.5: REG_BINARY hex round-trip, RAM tier badge, FSO AppCompat layers, Profile JSON & --revert-all
    {
        std::vector<uint8_t> raw = {0x32, 0x00, 0xFF, 0x0A};
        std::string hx = bytes_to_hex(raw);
        CHECK(hx == "3200FF0A");
        CHECK(hex_to_bytes(hx) == raw);
        CHECK(hex_to_bytes("ZZ").empty());
        CHECK(hex_to_bytes("123").empty());

        CHECK(format_ram_tier_badge(8192) == L"8 GB Class");
        CHECK(format_ram_tier_badge(16384) == L"16 GB Class");
        CHECK(format_ram_tier_badge(32768) == L"32 GB+ RAM");

        CHECK(!has_disable_fso_flag(L"~ RUNASADMIN"));
        CHECK(has_disable_fso_flag(L"~ RUNASADMIN DISABLEDXMAXIMIZEDWINDOWEDMODE"));
        std::wstring added = build_appcompat_fso_value(L"~ RUNASADMIN", true);
        CHECK(has_disable_fso_flag(added));
        CHECK(added.find(L"RUNASADMIN") != std::wstring::npos);
        std::wstring removed = build_appcompat_fso_value(added, false);
        CHECK(!has_disable_fso_flag(removed));
        CHECK(removed.find(L"RUNASADMIN") != std::wstring::npos);
        CHECK(build_appcompat_fso_value(L"~ DISABLEDXMAXIMIZEDWINDOWEDMODE", false).empty());

        std::vector<std::string> prof_in = {"power_plan", "mmcss", "net_tcp_bbr_cubic"};
        std::string prof_json = serialize_profile_json(prof_in);
        auto prof_out = parse_profile_json(prof_json);
        CHECK(prof_out == prof_in);
        CHECK(parse_profile_json("{}").empty());

        CHECK(has_cli_flag(L"FuckWindowsBai.exe --revert-all", L"--revert-all"));
        CHECK(is_newer_version(L"3.8.4", L"v3.8.5"));
    }

    // v3.8.6: Boot-loop & Windows logo freeze prevention guards
    CHECK(should_skip_tweak_for_balanced_preset(L"msi_mode"));
    CHECK(should_skip_tweak_for_balanced_preset(L"nvidia_gpu_tune"));
    CHECK(should_skip_tweak_for_balanced_preset(L"nvidia_driver_latency"));
    CHECK(should_skip_tweak_for_hardware(L"bcd_dynamic_tick", true, false, true));
    CHECK(!is_safe_msi_pci_device(L"Standard Enhanced PCI to USB Host Controller", L"usbehci"));
    CHECK(!is_safe_msi_pci_device(L"Standard OpenHCD USB Host Controller", L"usbohci"));
    CHECK(!is_safe_msi_pci_device(L"Microsoft Basic Display Adapter", L"BasicDisplay"));
    CHECK(is_safe_msi_pci_device(L"USB xHCI Compliant Host Controller", L"USBXHCI"));
    CHECK(is_safe_msi_pci_device(L"Radeon RX 580 Series", L"amdkmdag"));
    CHECK(is_protected_service_name(L"LSM"));
    CHECK(is_protected_service_name(L"ProfSvc"));
    CHECK(is_protected_service_name(L"Power"));
    CHECK(is_protected_service_name(L"StateRepository"));
    CHECK(is_newer_version(L"3.8.5", L"v3.8.6"));

    // v3.8.7: OS-corruption protection checks & version bump
    CHECK(is_protected_service_name(L"TrustedInstaller"));
    CHECK(is_protected_service_name(L"InstallService"));
    CHECK(is_protected_appx_package(L"Microsoft.WindowsStore"));
    CHECK(is_protected_appx_package(L"Microsoft.ScreenSketch"));
    CHECK(is_newer_version(L"3.8.6", L"v3.8.7"));

    // v3.8.8: Bloatware AV detector & MSI uninstall normalizer
    CHECK(is_bloatware_av_name(L"360 Total Security"));
    CHECK(is_bloatware_av_name(L"McAfee LiveSafe"));
    CHECK(is_bloatware_av_name(L"Avast Free Antivirus"));
    CHECK(is_bloatware_av_name(L"AVG AntiVirus Free"));
    CHECK(is_bloatware_av_name(L"Norton 360"));
    CHECK(is_bloatware_av_name(L"ByteFence Anti-Malware"));
    CHECK(!is_bloatware_av_name(L"Windows Defender"));
    CHECK(!is_bloatware_av_name(L"Microsoft Defender"));
    CHECK(!is_bloatware_av_name(L"Riot Vanguard"));
    CHECK(!is_bloatware_av_name(L"Steam"));
    CHECK(normalize_av_uninstall_cmd(L"MsiExec.exe /I{12345678-1234-1234-1234-1234567890AB}") ==
          L"MsiExec.exe /X{12345678-1234-1234-1234-1234567890AB} /qn /norestart");
    CHECK(normalize_av_uninstall_cmd(L"\"C:\\Program Files (x86)\\360\\Total Security\\Uninstall.exe\"") ==
          L"\"C:\\Program Files (x86)\\360\\Total Security\\Uninstall.exe\"");
    CHECK(!is_drift_trackable_tweak("bloatware_av_remove"));
    CHECK(is_newer_version(L"3.8.7", L"v3.8.8"));

    // v3.8.9: Expanded AV names & custom_av_names.txt matcher
    CHECK(is_bloatware_av_name(L"Avira Security"));
    CHECK(is_bloatware_av_name(L"Kaspersky Total Security"));
    CHECK(is_bloatware_av_name(L"IObit Malware Fighter"));
    CHECK(is_bloatware_av_name(L"CCleaner"));
    {
        std::vector<std::wstring> custom = {L"MyBloatAV", L"Windows Defender"};
        CHECK(matches_custom_av_name(L"MyBloatAV Pro 2026", custom));
        CHECK(!matches_custom_av_name(L"Windows Defender", custom));
        CHECK(!matches_custom_av_name(L"Riot Vanguard", custom));
    }
    CHECK(is_newer_version(L"3.8.8", L"v3.8.9"));

    // v3.9.0: Native AppX PackageFullName matcher, tooltips 88..92 & version bump
    CHECK(appx_full_name_matches_package(L"Microsoft.BingNews_4.55.62231.0_x64__8wekyb3d8bbwe", L"Microsoft.BingNews"));
    CHECK(!appx_full_name_matches_package(L"Microsoft.BingNewsExtra_1.0_x64__8wekyb3d8bbwe", L"Microsoft.BingNews"));
    CHECK(!appx_full_name_matches_package(L"Microsoft.BingNews", L"Microsoft.BingNews"));
    CHECK(!tooltip_for_hit(88, 0, 2).empty());
    CHECK(!tooltip_for_hit(89, 0, 2).empty());
    CHECK(!tooltip_for_hit(90, 0, 3).empty());
    CHECK(!tooltip_for_hit(91, 0, 3).empty());
    CHECK(!tooltip_for_hit(92, 0, 5).empty());
    CHECK(is_newer_version(L"3.8.9", L"v3.9.0"));

    // v3.9.1: All 13 newly added hover tooltips, 70-module label & version bump
    for (int k : {12, 15, 16, 19, 22, 24, 25, 26, 27, 28, 29, 33, 34}) {
        CHECK(!tooltip_for_hit(k, 0, 2).empty());
    }
    CHECK(tooltip_for_hit(66, 0, 0).find(L"70 modules") != std::wstring_view::npos);
    CHECK(is_newer_version(L"3.9.0", L"v3.9.1"));

    // v3.9.2: SHA256SUMS.txt URL extraction, checksum parsing, tooltips 93..94 & version bump
    {
        const std::string fake_rel =
            R"({"assets":[{"browser_download_url":"https://github.com/x/y/releases/download/v3.9.2/FuckWindowsBai-v3.9.2-win64.zip"},)"
            R"({"browser_download_url":"https://github.com/x/y/releases/download/v3.9.2/SHA256SUMS.txt"}]})";
        CHECK(find_sha256sums_download_url(fake_rel) ==
              "https://github.com/x/y/releases/download/v3.9.2/SHA256SUMS.txt");
        CHECK(find_sha256sums_download_url("{}").empty());

        const std::string sums =
            "\xEF\xBB\xBF"
            "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef  FuckWindowsBai-v3.9.2-win64.zip\r\n"
            "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa  other.zip\r\n";
        CHECK(parse_expected_sha256_for_asset(sums, "FuckWindowsBai-v3.9.2-win64.zip") ==
              "0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF");
        CHECK(parse_expected_sha256_for_asset(sums, "other.zip") ==
              "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA");
        CHECK(parse_expected_sha256_for_asset("not a hash", "x.zip").empty());
        CHECK(!tooltip_for_hit(93, 0, 0).empty());
        CHECK(!tooltip_for_hit(94, 0, 0).empty());
        CHECK(is_newer_version(L"3.9.1", L"v3.9.2"));
    }

    // v3.9.3: Sanitized clipboard paste helper & version bump
    {
        std::wstring host;
        append_sanitized_input(host, L" 1.1.1.1 \r\nignored", 16, false);
        CHECK(host == L"1.1.1.1");

        std::wstring q = L"amd ";
        append_sanitized_input(q, L"radeon\tgpu\nnext", 10, true);
        CHECK(q == L"amd radeon");

        std::wstring capped = L"abc";
        append_sanitized_input(capped, L"defgh", 5, true);
        CHECK(capped == L"abcde");

        CHECK(is_newer_version(L"3.9.2", L"v3.9.3"));
    }

    // v3.9.4: EcoQoS background hog classifier, EasyAntiCheat_EOS protection, tooltips 95..98 & version bump
    CHECK(is_protected_process_for_kill(L"EasyAntiCheat_EOS.exe"));
    CHECK(is_ecoqos_throttle_target(L"chrome.exe"));
    CHECK(is_ecoqos_throttle_target(L"steamwebhelper.exe"));
    CHECK(is_ecoqos_throttle_target(L"Spotify.exe"));
    CHECK(!is_ecoqos_throttle_target(L"Discord.exe"));
    CHECK(!is_ecoqos_throttle_target(L"IDMan.exe"));
    CHECK(!is_ecoqos_throttle_target(L"TslGame.exe"));
    CHECK(!is_ecoqos_throttle_target(L"BEService.exe"));
    CHECK(!is_ecoqos_throttle_target(L"vgc.exe"));
    CHECK(!is_ecoqos_throttle_target(L"chrome.exe", L"chrome.exe"));
    CHECK(!tooltip_for_hit(95, 0, 4).empty());
    CHECK(!tooltip_for_hit(96, 0, 4).empty());
    CHECK(!tooltip_for_hit(97, 0, 2).empty());
    CHECK(!tooltip_for_hit(98, 0, 2).empty());
    CHECK(is_newer_version(L"3.9.3", L"v3.9.4"));

    // v3.9.5: Version bump check
    CHECK(is_newer_version(L"3.9.4", L"v3.9.5"));

    // v3.9.6: Boost-only tooltip check & version bump
    CHECK(tooltip_for_hit(97, 0, 2).find(L"no auto-launch") != std::wstring_view::npos);
    CHECK(is_newer_version(L"3.9.5", L"v3.9.6"));

    // v3.9.7: Tooltip dwell/fade curve & version bump
    CHECK(compute_tooltip_alpha(0.0) == 0.0f);
    CHECK(compute_tooltip_alpha(379.0) == 0.0f);
    CHECK(compute_tooltip_alpha(440.0) > 0.45f && compute_tooltip_alpha(440.0) < 0.55f);
    CHECK(compute_tooltip_alpha(600.0) == 1.0f);
    CHECK(is_newer_version(L"3.9.6", L"v3.9.7"));

    // v4.0.0: Virtual/VPN NIC adapter filter & version bump
    CHECK(is_virtual_or_vpn_adapter(L"Hyper-V Virtual Ethernet Adapter", L"vEthernet (WSL)"));
    CHECK(is_virtual_or_vpn_adapter(L"WireGuard Tunnel", L"wg0"));
    CHECK(is_virtual_or_vpn_adapter(L"Wintun Userspace Tunnel", L"Tailscale"));
    CHECK(is_virtual_or_vpn_adapter(L"CloudflareWARP", L"CloudflareWARP"));
    CHECK(is_virtual_or_vpn_adapter(L"VMware Virtual Ethernet Adapter for VMnet8", L"VMware Network Adapter VMnet8"));
    CHECK(is_virtual_or_vpn_adapter(L"TAP-Windows Adapter V9", L"OpenVPN TAP"));
    CHECK(!is_virtual_or_vpn_adapter(L"Realtek PCIe GbE Family Controller", L"Ethernet"));
    CHECK(!is_virtual_or_vpn_adapter(L"Intel(R) Wi-Fi 6 AX200 160MHz", L"Wi-Fi"));
    CHECK(!is_virtual_or_vpn_adapter(L"Intel(R) Ethernet Controller (3) I225-V", L"Ethernet 2"));
    CHECK(is_newer_version(L"3.9.7", L"v4.0.0"));
    CHECK(!is_newer_version(L"4.0.0", L"v3.9.7"));

    // v4.1.0: SMBIOS Type 17 RAM speed/channel parser & version bump
    {
        struct TestDimm { unsigned int sz; unsigned char mtype; unsigned int rated; unsigned int cfg; };
        auto make_smbios_type17 = [](const std::vector<TestDimm>& dimms) {
            std::vector<unsigned char> tbl;
            for (const auto& d : dimms) {
                const auto sz = d.sz;
                const auto mtype = d.mtype;
                const auto rated = d.rated;
                const auto cfg = d.cfg;
                std::vector<unsigned char> rec(0x22, 0);
                rec[0] = 17;   // Type 17 Memory Device
                rec[1] = 0x22; // Formatted length
                rec[0x0C] = static_cast<unsigned char>(sz & 0xFF);
                rec[0x0D] = static_cast<unsigned char>((sz >> 8) & 0xFF);
                rec[0x12] = mtype;
                rec[0x15] = static_cast<unsigned char>(rated & 0xFF);
                rec[0x16] = static_cast<unsigned char>((rated >> 8) & 0xFF);
                rec[0x20] = static_cast<unsigned char>(cfg & 0xFF);
                rec[0x21] = static_cast<unsigned char>((cfg >> 8) & 0xFF);
                tbl.insert(tbl.end(), rec.begin(), rec.end());
                tbl.push_back(0); tbl.push_back(0); // empty string table terminator
            }
            // Type 127 End-of-table
            tbl.push_back(127); tbl.push_back(4); tbl.push_back(0); tbl.push_back(0);
            tbl.push_back(0); tbl.push_back(0);

            std::vector<unsigned char> raw(8, 0);
            size_t tlen = tbl.size();
            raw[4] = static_cast<unsigned char>(tlen & 0xFF);
            raw[5] = static_cast<unsigned char>((tlen >> 8) & 0xFF);
            raw[6] = static_cast<unsigned char>((tlen >> 16) & 0xFF);
            raw[7] = static_cast<unsigned char>((tlen >> 24) & 0xFF);
            raw.insert(raw.end(), tbl.begin(), tbl.end());
            return raw;
        };

        // 1. Dual-channel DDR4 @ 3200 MT/s (XMP ON)
        auto ddr4_ok = make_smbios_type17({{8192, 0x1A, 3200, 3200}, {8192, 0x1A, 3200, 3200}});
        auto r1 = parse_smbios_ram_info(ddr4_ok.data(), ddr4_ok.size());
        CHECK(r1.populated_dimms == 2);
        CHECK(r1.speed_mts == 3200);
        CHECK(!r1.single_channel && !r1.xmp_likely_off);
        CHECK(format_smbios_ram_summary(r1) == L"DDR4 2x DIMM @ 3200 MT/s");

        // 2. Single-channel DDR4 @ 2133 MT/s (XMP OFF + Single-Ch warning) + empty slot ignored
        auto ddr4_warn = make_smbios_type17({{16384, 0x1A, 3200, 2133}, {0, 0x1A, 0, 0}});
        auto r2 = parse_smbios_ram_info(ddr4_warn.data(), ddr4_warn.size());
        CHECK(r2.populated_dimms == 1);
        CHECK(r2.single_channel && r2.xmp_likely_off);
        CHECK(format_smbios_ram_summary(r2).find(L"Single-Ch!") != std::wstring::npos);
        CHECK(format_smbios_ram_summary(r2).find(L"XMP/EXPO") != std::wstring::npos);

        // 3. DDR5 @ 4800 MT/s JEDEC fallback vs 6000 MT/s EXPO
        auto ddr5_stock = make_smbios_type17({{16384, 0x22, 4800, 4800}, {16384, 0x22, 4800, 4800}});
        auto r3 = parse_smbios_ram_info(ddr5_stock.data(), ddr5_stock.size());
        CHECK(r3.xmp_likely_off && !r3.single_channel);

        auto ddr5_expo = make_smbios_type17({{16384, 0x22, 6000, 6000}, {16384, 0x22, 6000, 6000}});
        auto r4 = parse_smbios_ram_info(ddr5_expo.data(), ddr5_expo.size());
        CHECK(!r4.xmp_likely_off && r4.speed_mts == 6000);

        // 4. Malformed / empty buffer safety
        CHECK(parse_smbios_ram_info(nullptr, 0).populated_dimms == 0);
        unsigned char tiny[6]{};
        CHECK(parse_smbios_ram_info(tiny, sizeof(tiny)).populated_dimms == 0);

        CHECK(is_newer_version(L"4.0.0", L"v4.1.0"));
    }

    if (g_failed == 0) {
        std::cout << "[PASS] All 518 FuckWindowsBai unit tests passed.\n";
        return 0;
    }
    std::cerr << "[FAIL] " << g_failed << " test(s) failed.\n";
    return 1;
}
