#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <cwctype>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace maxopt::logic {

inline std::array<int, 3> parse_semver(std::wstring_view ver) {
    std::array<int, 3> out{0, 0, 0};
    size_t idx = 0;
    while (idx < ver.size() && (ver[idx] == L' ' || ver[idx] == L'\t')) ++idx;
    if (idx < ver.size() && (ver[idx] == L'v' || ver[idx] == L'V')) ++idx;
    int part = 0;
    int cur = 0;
    bool has_digit = false;
    for (; idx < ver.size() && part < 3; ++idx) {
        wchar_t c = ver[idx];
        if (c >= L'0' && c <= L'9') {
            cur = cur * 10 + (c - L'0');
            has_digit = true;
        } else if (c == L'.') {
            out[static_cast<size_t>(part++)] = cur;
            cur = 0;
            has_digit = false;
        } else {
            break;
        }
    }
    if (part < 3 && has_digit) out[static_cast<size_t>(part)] = cur;
    return out;
}

inline bool is_newer_version(std::wstring_view current, std::wstring_view latest) {
    return parse_semver(latest) > parse_semver(current);
}

inline std::string json_escape(std::string_view s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '"':  out += "\\\""; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:   out += c; break;
        }
    }
    return out;
}

inline std::string extract_json_string(std::string_view body, std::string_view key, size_t start_pos = 0) {
    std::string needle;
    needle.reserve(key.size() + 2);
    needle.push_back('"');
    needle.append(key);
    needle.push_back('"');

    size_t pos = body.find(needle, start_pos);
    if (pos == std::string_view::npos) return {};
    pos = body.find(':', pos + needle.size());
    if (pos == std::string_view::npos) return {};
    ++pos;
    while (pos < body.size() && (body[pos] == ' ' || body[pos] == '\t' || body[pos] == '\r' || body[pos] == '\n')) {
        ++pos;
    }
    if (pos >= body.size() || body[pos] != '"') return {};
    ++pos;

    std::string out;
    while (pos < body.size() && body[pos] != '"') {
        if (body[pos] == '\\' && pos + 1 < body.size()) {
            ++pos;
            switch (body[pos]) {
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                default:  out.push_back(body[pos]); break;
            }
        } else {
            out.push_back(body[pos]);
        }
        ++pos;
    }
    return out;
}

inline bool ends_with_ci(std::string_view s, std::string_view suffix) {
    if (s.size() < suffix.size()) return false;
    size_t off = s.size() - suffix.size();
    for (size_t i = 0; i < suffix.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(s[off + i])) !=
            std::tolower(static_cast<unsigned char>(suffix[i]))) {
            return false;
        }
    }
    return true;
}

inline std::string find_zip_download_url(std::string_view body) {
    std::string fallback;
    size_t pos = 0;
    while (true) {
        size_t found = body.find("\"browser_download_url\"", pos);
        if (found == std::string_view::npos) break;
        std::string url = extract_json_string(body, "browser_download_url", found);
        if (ends_with_ci(url, "-win64.zip")) return url;
        if (fallback.empty() && ends_with_ci(url, ".zip")) fallback = url;
        pos = found + 22;
    }
    return fallback;
}

inline std::string tsv_escape(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '\t': out += "\\t"; break;
            case '\r': out += "\\r"; break;
            case '\n': out += "\\n"; break;
            default:   out.push_back(c); break;
        }
    }
    return out;
}

inline std::string tsv_unescape(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            ++i;
            switch (s[i]) {
                case 't': out.push_back('\t'); break;
                case 'r': out.push_back('\r'); break;
                case 'n': out.push_back('\n'); break;
                case '\\': out.push_back('\\'); break;
                default:  out.push_back(s[i]); break;
            }
        } else {
            out.push_back(s[i]);
        }
    }
    return out;
}

inline std::vector<std::string> split_tsv_line(std::string_view line) {
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    std::vector<std::string> parts;
    size_t start = 0;
    while (true) {
        size_t tab = line.find('\t', start);
        if (tab == std::string_view::npos) {
            parts.emplace_back(tsv_unescape(line.substr(start)));
            break;
        }
        parts.emplace_back(tsv_unescape(line.substr(start, tab - start)));
        start = tab + 1;
    }
    return parts;
}

inline std::wstring ps_escape_single_quoted(std::wstring_view s) {
    std::wstring out;
    out.reserve(s.size() + 4);
    for (wchar_t c : s) {
        if (c == L'\'') out += L"''";
        else out.push_back(c);
    }
    return out;
}

inline std::optional<int> parse_nonneg_int(std::string_view s) {
    size_t i = 0;
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    if (i >= s.size() || !std::isdigit(static_cast<unsigned char>(s[i]))) return std::nullopt;
    int val = 0;
    while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) {
        int d = s[i] - '0';
        if (val > (2147483647 - d) / 10) return std::nullopt;
        val = val * 10 + d;
        ++i;
    }
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    if (i != s.size()) return std::nullopt;
    return val;
}

inline bool iequals_wide(std::wstring_view a, std::wstring_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::towlower(a[i]) != std::towlower(b[i])) return false;
    }
    return true;
}

inline bool is_protected_service_name(std::wstring_view svc) {
    static constexpr std::wstring_view kProtected[] = {
        L"vgc", L"vgk", L"EventLog", L"BFE", L"mpssvc", L"CryptSvc",
        L"Dhcp", L"Dnscache", L"NlaSvc", L"WinDefend", L"SecurityHealthService",
        L"AppXSvc", L"InstallService", L"GamingServices", L"GamingServicesNet",
        L"TrustedInstaller", L"RpcSs", L"DcomLaunch", L"PlugPlay", L"AudioSrv"
    };
    for (auto p : kProtected) {
        if (iequals_wide(svc, p)) return true;
    }
    return false;
}

inline float clamp_scroll(float current, float delta_notches, float step, float max_scroll) {
    float hi = std::max(0.0f, max_scroll);
    return std::clamp(current - delta_notches * step, 0.0f, hi);
}

struct RectF {
    float left = 0.0f;
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;
};

inline std::optional<RectF> clip_rect_vertical(RectF r, float min_y, float max_y) {
    float t = std::max(r.top, min_y);
    float b = std::min(r.bottom, max_y);
    if (b <= t || r.right <= r.left) return std::nullopt;
    return RectF{r.left, t, r.right, b};
}

} // namespace maxopt::logic
