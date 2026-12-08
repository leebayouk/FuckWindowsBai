#include "core/pure_logic.hpp"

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

    if (g_failed == 0) {
        std::cout << "[PASS] All 32 FuckWindowsBai unit tests passed.\n";
        return 0;
    }
    std::cerr << "[FAIL] " << g_failed << " test(s) failed.\n";
    return 1;
}
