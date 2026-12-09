#pragma once

#include <algorithm>
#include <cmath>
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

inline bool matches_per_user_service_instance(std::wstring_view service_name, std::wstring_view base_prefix) {
    if (iequals_wide(service_name, base_prefix)) return true;
    if (service_name.size() <= base_prefix.size() + 1) return false;
    if (!iequals_wide(service_name.substr(0, base_prefix.size()), base_prefix)) return false;
    return service_name[base_prefix.size()] == L'_';
}

inline bool is_protected_service_name(std::wstring_view svc) {
    static constexpr std::wstring_view kProtected[] = {
        L"vgc", L"vgk", L"EventLog", L"BFE", L"mpssvc", L"CryptSvc",
        L"Dhcp", L"Dnscache", L"NlaSvc", L"WinDefend", L"SecurityHealthService",
        L"AppXSvc", L"InstallService", L"GamingServices", L"GamingServicesNet",
        L"TrustedInstaller", L"RpcSs", L"DcomLaunch", L"PlugPlay", L"AudioSrv",
        L"W32Time", L"Winmgmt"
    };
    for (auto p : kProtected) {
        if (iequals_wide(svc, p)) return true;
    }
    // Protect Snip & Sketch (Win+Shift+S) capture service and Clipboard History per-user hosts
    static constexpr std::wstring_view kProtectedPerUser[] = {
        L"CaptureService", L"cbdhsvc"
    };
    for (auto base : kProtectedPerUser) {
        if (matches_per_user_service_instance(svc, base)) return true;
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


inline bool contains_ci_wide(std::wstring_view haystack, std::wstring_view needle) {
    if (needle.empty()) return true;
    if (needle.size() > haystack.size()) return false;
    for (size_t i = 0; i <= haystack.size() - needle.size(); ++i) {
        bool match = true;
        for (size_t j = 0; j < needle.size(); ++j) {
            if (std::towlower(haystack[i + j]) != std::towlower(needle[j])) {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}

inline bool is_protected_startup_app(std::wstring_view name, std::wstring_view command) {
    static constexpr std::wstring_view kProtectedTokens[] = {
        L"vgtray", L"vgc", L"vgk", L"riot vanguard",
        L"securityhealth", L"windefend", L"msascui",
        L"rtkauduservice", L"realtek", L"ravbg64", L"rthdvcpl",
        L"nvcontainer", L"nvbackend", L"igfx", L"radeonsoftware", L"amdrsserv",
        L"syntpenh", L"etdctrl", L"ctfmon", L"explorer.exe",
        L"windows defender", L"fuckwindowsbai"
    };
    for (auto tok : kProtectedTokens) {
        if (contains_ci_wide(name, tok) || contains_ci_wide(command, tok)) {
            return true;
        }
    }
    return false;
}

inline bool is_safe_startup_service(std::wstring_view svc) {
    if (is_protected_service_name(svc)) return false;
    static constexpr std::wstring_view kSafeServices[] = {
        L"DiagTrack", L"dmwappushservice", L"MapsBroker", L"WerSvc",
        L"SysMain", L"WSearch", L"DPS", L"WdiServiceHost", L"WdiSystemHost",
        L"PcaSvc", L"TrkWks", L"lfsvc", L"PhoneSvc", L"SCardSvr",
        L"WalletService", L"WMPNetworkSvc", L"RemoteRegistry", L"TabletInputService",
        L"Spooler", L"bthserv", L"WbioSrvc", L"Fax", L"RetailDemo",
        L"edgeupdate", L"edgeupdatem", L"gupdate", L"gupdatem",
        L"AdobeARMservice", L"MicrosoftEdgeElevationService", L"wisvc"
    };
    for (auto s : kSafeServices) {
        if (iequals_wide(svc, s)) return true;
    }
    return false;
}

inline bool startup_approved_is_disabled(const unsigned char* data, size_t len) {
    if (!data || len < 1) return false;
    // Windows StartupApproved binary: odd first byte (e.g. 0x03) = disabled, even (0x02/0x06) = enabled
    return (data[0] & 0x01) != 0;
}


inline bool is_nvidia_adapter_match(std::wstring_view provider, std::wstring_view matching_id) {
    return contains_ci_wide(provider, L"nvidia") || contains_ci_wide(matching_id, L"ven_10de");
}

inline bool is_amd_adapter_match(std::wstring_view provider, std::wstring_view matching_id) {
    return contains_ci_wide(provider, L"advanced micro devices") ||
           contains_ci_wide(provider, L"amd") ||
           contains_ci_wide(matching_id, L"ven_1002");
}


inline std::array<unsigned char, 8> encode_affinity_mask(unsigned int core_index) {
    std::array<unsigned char, 8> bytes{};
    unsigned long long mask = (core_index < 64u) ? (1ULL << core_index) : 1ULL;
    for (size_t i = 0; i < 8; ++i) {
        bytes[i] = static_cast<unsigned char>((mask >> (i * 8)) & 0xFFULL);
    }
    return bytes;
}

inline unsigned int pick_irq_core(unsigned int logical_cpus, unsigned int device_slot) {
    if (logical_cpus <= 1) return 0;
    // Keep interrupts off Core 0 by cycling across cores 1..(logical_cpus-1), capped at 63
    unsigned int usable = std::min<unsigned int>(logical_cpus, 64u) - 1u;
    return 1u + (device_slot % usable);
}

struct DnsCandidate {
    std::wstring name;
    std::wstring primary;
    std::wstring secondary;
    int rtt_ms = -1; // <0 means unreachable
};

inline int pick_fastest_dns_index(const std::vector<DnsCandidate>& candidates) {
    int best_idx = -1;
    int best_rtt = 2147483647;
    for (size_t i = 0; i < candidates.size(); ++i) {
        if (candidates[i].rtt_ms >= 0 && candidates[i].rtt_ms < best_rtt) {
            best_rtt = candidates[i].rtt_ms;
            best_idx = static_cast<int>(i);
        }
    }
    return best_idx;
}

inline std::string serialize_profile_json(const std::vector<std::string>& tweak_ids) {
    std::string out = "{\n  \"app\": \"FuckWindowsBai\",\n  \"applied_tweaks\": [\n";
    for (size_t i = 0; i < tweak_ids.size(); ++i) {
        out += "    \"" + json_escape(tweak_ids[i]) + "\"";
        if (i + 1 < tweak_ids.size()) out += ",";
        out += "\n";
    }
    out += "  ]\n}\n";
    return out;
}

inline std::vector<std::string> parse_profile_json(std::string_view body) {
    std::vector<std::string> ids;
    size_t pos = body.find("\"applied_tweaks\"");
    if (pos == std::string_view::npos) return ids;
    pos = body.find('[', pos);
    if (pos == std::string_view::npos) return ids;
    size_t end = body.find(']', pos);
    if (end == std::string_view::npos) return ids;

    ++pos;
    while (pos < end) {
        size_t q1 = body.find('"', pos);
        if (q1 == std::string_view::npos || q1 >= end) break;
        ++q1;
        std::string item;
        while (q1 < end && body[q1] != '"') {
            if (body[q1] == '\\' && q1 + 1 < end) {
                ++q1;
                item.push_back(body[q1]);
            } else {
                item.push_back(body[q1]);
            }
            ++q1;
        }
        if (!item.empty()) ids.push_back(std::move(item));
        pos = q1 + 1;
    }
    return ids;
}


inline bool is_protected_appx_package(std::wstring_view name) {
    static constexpr std::wstring_view kProtTokens[] = {
        L"Microsoft.WindowsStore", L"Microsoft.StorePurchaseApp",
        L"Microsoft.DesktopAppInstaller", L"Microsoft.VCLibs",
        L"Microsoft.UI.Xaml", L"Microsoft.NET.Native",
        L"Microsoft.WebView2", L"Microsoft.GamingServices",
        L"Microsoft.XboxIdentityProvider", L"Microsoft.SecHealthUI",
        L"Microsoft.Windows.ShellExperienceHost", L"Microsoft.Windows.StartMenuExperienceHost",
        L"MicrosoftWindows.Client", L"Windows.CBSPreview",
        L"Microsoft.HEIFImageExtension", L"Microsoft.VP9VideoExtensions",
        L"Microsoft.WebMediaExtensions", L"Microsoft.WindowsTerminal",
        L"Microsoft.WindowsNotepad", L"Microsoft.WindowsCalculator",
        L"Microsoft.ScreenSketch"
    };
    for (auto tok : kProtTokens) {
        if (contains_ci_wide(name, tok)) return true;
    }
    return false;
}

inline bool is_competitive_game_exe(std::wstring_view exe) {
    static constexpr std::wstring_view kGames[] = {
        L"VALORANT-Win64-Shipping.exe", L"cs2.exe", L"GeometryDash.exe",
        L"FortniteClient-Win64-Shipping.exe", L"r5apex.exe", L"Overwatch.exe"
    };
    for (auto g : kGames) {
        if (iequals_wide(exe, g)) return true;
    }
    return false;
}

inline bool is_throttlable_bg_exe(std::wstring_view exe) {
    static constexpr std::wstring_view kBg[] = {
        L"chrome.exe", L"msedge.exe", L"opera.exe", L"firefox.exe",
        L"Discord.exe", L"Spotify.exe", L"steamwebhelper.exe",
        L"OneDrive.exe", L"ms-teams.exe", L"Teams.exe", L"EpicGamesLauncher.exe"
    };
    for (auto b : kBg) {
        if (iequals_wide(exe, b)) return true;
    }
    return false;
}

// filter_mode: 0=All, 1=Applied, 2=Default/Partial, 3=RebootNeeded, 4=Optional
// state_code: 0=Default, 1=Applied, 2=Partial, 3=RebootNeeded, 4=Error
inline bool matches_tweak_filter(
    std::wstring_view name, std::wstring_view desc, std::wstring_view query,
    int filter_mode, int state_code, bool is_optional) {
    if (!query.empty()) {
        if (!contains_ci_wide(name, query) && !contains_ci_wide(desc, query)) return false;
    }
    switch (filter_mode) {
        case 1: return state_code == 1 || state_code == 3;
        case 2: return state_code == 0 || state_code == 2;
        case 3: return state_code == 3;
        case 4: return is_optional;
        default: return true;
    }
}

inline bool parse_bcd_disabledynamictick_yes(std::string_view out) {
    size_t pos = 0;
    while (pos < out.size()) {
        size_t nl = out.find('\n', pos);
        std::string_view line = (nl == std::string_view::npos) ? out.substr(pos) : out.substr(pos, nl - pos);
        std::string lower;
        lower.reserve(line.size());
        for (char c : line) lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        if (lower.find("disabledynamictick") != std::string::npos) {
            return lower.find("yes") != std::string::npos || lower.find("true") != std::string::npos;
        }
        if (nl == std::string_view::npos) break;
        pos = nl + 1;
    }
    return false;
}


inline bool is_ram_safe_for_no_compression(unsigned long long total_ram_mb) {
    // Only disable Memory Compression on systems with >= 12 GB RAM (16 GB+ recommended)
    return total_ram_mb >= 12000ULL;
}

inline float compute_progress_ratio(int done, int total) {
    if (total <= 0) return 0.0f;
    return std::clamp(static_cast<float>(done) / static_cast<float>(total), 0.0f, 1.0f);
}


// vendor_req: 0=Any, 1=Nvidia, 2=Amd
inline bool should_show_gpu_tweak(int vendor_req, bool has_nvidia, bool has_amd) {
    if (vendor_req == 1) return has_nvidia;
    if (vendor_req == 2) return has_amd;
    return true;
}



inline bool is_access_denied_code(unsigned long win32_err) {
    return win32_err == 5UL;
}

inline bool should_attempt_registry_fallback(unsigned long scm_err) {
    return scm_err == 5UL || scm_err == 1051UL || scm_err == 1052UL || scm_err == 1061UL;
}

inline float clamp_modal_scroll(float current, float delta_notches, float step, float content_h, float viewport_h) {
    float max_s = std::max(0.0f, content_h - viewport_h);
    return std::clamp(current - delta_notches * step, 0.0f, max_s);
}


// Main nav: 0=Performance, 1=Debloat, 2=Live Tools, 3=Profiles & Backups
// Returns Category index (0..7) or -1 if not a category sub-tab
inline int map_nav_to_category(int main_nav, int sub_tab) {
    if (main_nav == 0 && sub_tab >= 0 && sub_tab <= 3) return sub_tab;         // CpuKernel..MemoryStorage (0..3)
    if (main_nav == 1 && sub_tab >= 0 && sub_tab <= 3) return 4 + sub_tab;     // AppsDebloat..DailyApps (4..7)
    return -1;
}

inline int map_ctrl_digit_to_nav(unsigned int vk, int nav_count) {
    if (vk >= '1' && vk <= '9') {
        int idx = static_cast<int>(vk - '1');
        if (idx >= 0 && idx < nav_count) return idx;
    }
    return -1;
}


inline std::optional<bool> read_json_bool_field(std::string_view json, std::string_view key) {
    std::string needle;
    needle.reserve(key.size() + 2);
    needle.push_back('"');
    needle.append(key);
    needle.push_back('"');

    size_t pos = json.find(needle);
    if (pos == std::string_view::npos) return std::nullopt;
    pos = json.find(':', pos + needle.size());
    if (pos == std::string_view::npos) return std::nullopt;
    ++pos;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) ++pos;
    if (json.substr(pos, 4) == "true") return true;
    if (json.substr(pos, 5) == "false") return false;
    return std::nullopt;
}

inline std::string patch_json_bool_field(std::string_view json, std::string_view key, bool val) {
    const std::string val_str = val ? "true" : "false";
    std::string needle;
    needle.reserve(key.size() + 2);
    needle.push_back('"');
    needle.append(key);
    needle.push_back('"');

    size_t pos = json.find(needle);
    if (pos != std::string_view::npos) {
        size_t colon = json.find(':', pos + needle.size());
        if (colon != std::string_view::npos) {
            size_t vstart = colon + 1;
            while (vstart < json.size() && std::isspace(static_cast<unsigned char>(json[vstart]))) ++vstart;
            size_t vend = vstart;
            while (vend < json.size() && std::isalpha(static_cast<unsigned char>(json[vend]))) ++vend;
            std::string out(json);
            out.replace(vstart, vend - vstart, val_str);
            return out;
        }
    }

    // Insert before closing brace of JSON object
    size_t rbrace = json.rfind('}');
    if (rbrace == std::string_view::npos) {
        return "{\n  " + needle + ": " + val_str + "\n}\n";
    }
    size_t prev = rbrace;
    while (prev > 0 && std::isspace(static_cast<unsigned char>(json[prev - 1]))) --prev;
    bool has_entries = (prev > 0 && json[prev - 1] != '{');
    std::string out(json.substr(0, prev));
    if (has_entries && json[prev - 1] != ',') out += ",";
    out += "\n  " + needle + ": " + val_str + "\n";
    out.append(json.substr(rbrace));
    return out;
}

inline std::optional<std::string> read_kv_line(std::string_view text, std::string_view key, char sep = '=') {
    size_t pos = 0;
    while (pos < text.size()) {
        size_t nl = text.find('\n', pos);
        std::string_view line = (nl == std::string_view::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        size_t s = 0;
        while (s < line.size() && (line[s] == ' ' || line[s] == '\t')) ++s;
        std::string_view trimmed = line.substr(s);
        if (trimmed.size() > key.size() && trimmed.substr(0, key.size()) == key) {
            size_t k = key.size();
            while (k < trimmed.size() && (trimmed[k] == ' ' || trimmed[k] == '\t')) ++k;
            if (k < trimmed.size() && trimmed[k] == sep) {
                ++k;
                while (k < trimmed.size() && (trimmed[k] == ' ' || trimmed[k] == '\t')) ++k;
                return std::string(trimmed.substr(k));
            }
        }
        if (nl == std::string_view::npos) break;
        pos = nl + 1;
    }
    return std::nullopt;
}

inline std::string patch_kv_line(std::string_view text, std::string_view key, std::string_view new_val, char sep = '=', bool space_after_sep = false) {
    std::string out;
    out.reserve(text.size() + key.size() + new_val.size() + 8);
    bool replaced = false;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t nl = text.find('\n', pos);
        std::string_view raw_line = (nl == std::string_view::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
        bool had_cr = (!raw_line.empty() && raw_line.back() == '\r');
        std::string_view line = had_cr ? raw_line.substr(0, raw_line.size() - 1) : raw_line;

        size_t indent = 0;
        while (indent < line.size() && (line[indent] == ' ' || line[indent] == '\t')) ++indent;
        std::string_view trimmed = line.substr(indent);

        bool matched = false;
        if (!replaced && trimmed.size() > key.size() && trimmed.substr(0, key.size()) == key) {
            size_t k = key.size();
            while (k < trimmed.size() && (trimmed[k] == ' ' || trimmed[k] == '\t')) ++k;
            if (k < trimmed.size() && trimmed[k] == sep) matched = true;
        }

        if (matched) {
            out.append(line.substr(0, indent));
            out.append(key);
            out.push_back(sep);
            if (space_after_sep) out.push_back(' ');
            out.append(new_val);
            if (had_cr) out.push_back('\r');
            if (nl != std::string_view::npos) out.push_back('\n');
            replaced = true;
        } else {
            out.append(raw_line);
            if (nl != std::string_view::npos) out.push_back('\n');
        }

        if (nl == std::string_view::npos) break;
        pos = nl + 1;
    }

    if (!replaced) {
        if (!out.empty() && out.back() != '\n') out.push_back('\n');
        out.append(key);
        out.push_back(sep);
        if (space_after_sep) out.push_back(' ');
        out.append(new_val);
        out.push_back('\n');
    }
    return out;
}


struct TooltipRect {
    float left = 0.0f;
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;
};

inline TooltipRect compute_tooltip_rect(
    float mouse_x, float mouse_y, float box_w, float box_h, float win_w, float win_h) {
    constexpr float kPad = 10.0f;
    float x = mouse_x + 14.0f;
    float y = mouse_y + 20.0f;
    if (x + box_w + kPad > win_w) {
        x = mouse_x - box_w - 12.0f;
    }
    if (y + box_h + kPad > win_h) {
        y = mouse_y - box_h - 12.0f;
    }
    x = std::clamp(x, kPad, std::max(kPad, win_w - box_w - kPad));
    y = std::clamp(y, kPad, std::max(kPad, win_h - box_h - kPad));
    return {x, y, x + box_w, y + box_h};
}

inline std::wstring_view tooltip_for_hit(int kind, int param, int selected_nav) {
    switch (kind) {
        case 1: // Main nav tabs (4-tab rail)
            switch (param) {
                case 0: return L"Performance: CPU, GPU, Network, and Memory/Storage latency optimizations (Ctrl+1).";
                case 1: return L"Debloat: MS Apps, Services, Defender/Updates, and Daily Apps (Ctrl+2).";
                case 2: return L"Live Tools: Game Booster, Auto-Purge RAM, Startup Manager, AppX Browser, Task Manager & Troubleshooter (Ctrl+3).";
                case 3: return L"Profiles & Backups: Safe Gaming Preset, Restore Points, JSON Profiles, Hardware Status & Session Log (Ctrl+4).";
                default: return {};
            }
        case 4:  return L"Creates a Windows System Restore Point and saves a local JSON rollback snapshot.";
        case 5:  return L"Applies all recommended Vanguard-Safe tweaks at once (automatically skips Optional/Advanced items).";
        case 6:  return L"Reverts all modified tweaks back to your saved snapshot or stock Windows defaults.";
        case 9:  return L"Open detailed guide: exact changes, what happens when enabled/disabled, and safety notes.";
        case 10: return L"Checks GitHub Releases for a newer version of FuckWindowsBai (or installs if available).";
        case 11: return L"About FuckWindowsBai, detected hardware summary, and snapshot/log folder paths.";
        case 17: return L"Disables all non-essential startup apps & services while keeping System / AC items intact.";
        case 18: return L"Re-enables all listed startup apps and services.";
        case 20: return L"Export your currently applied tweaks to a portable .json profile file.";
        case 21: return L"Import a saved .json profile and apply its tweaks in one click.";
        case 23: return L"Search across all tweaks in every category (shortcut: Ctrl+F, press Esc to clear).";
        case 30: return L"Game Booster: Watches for competitive games, purges standby RAM on launch, and lowers background app priority.";
        case 31: return L"Auto-Purge RAM: Automatically flushes the standby memory list whenever free RAM drops below 2 GB.";
        case 32: return L"Minimize FuckWindowsBai to the Windows system tray (right-click tray icon for quick actions).";
        case 35: return L"Open the persistent timestamped session log (%ProgramData%\\FuckWindowsBai\\logs\\session.log).";
        case 36: return L"View the 3 most recent FuckWindowsBai updates and changelog highlights.";
        case 39: // Sub-tabs
            if (selected_nav == 0) {
                switch (param) {
                    case 0: return L"Power plan, CPU boost ramp, MMCSS, kernel residency, timer resolution, and game IFEO priority.";
                    case 1: return L"PCIe MSI mode, IRQ core affinity, HAGS/MPO, vendor GPU tuning, input & audio latency.";
                    case 2: return L"NIC low-latency, TCP/QoS, RSC/LSO, multi-core RSS, AFD/NDU, DNS benchmark, and stack reset.";
                    case 3: return L"Svchost consolidation, standby RAM purge, SSD TRIM, NVMe sleep off, shader cache cleaner.";
                    default: return {};
                }
            } else if (selected_nav == 1) {
                switch (param) {
                    case 0: return L"Consumer AppX strip, Copilot/Game DVR policies, Edge/OneDrive, visual preset, and classic menu.";
                    case 1: return L"Telemetry services, deep 16-service strip, Ultra Custom-OS process strip, ETW loggers, and tasks.";
                    case 2: return L"Defender low-CPU gaming exclusions, optional Defender disabler, and optional Windows Update disabler.";
                    case 3: return L"Optimize Discord, Steam, Chrome/Brave/Edge, Spotify, Riot/Epic clean exit, and app caches.";
                    default: return {};
                }
            } else if (selected_nav == 2) {
                switch (param) {
                    case 0: return L"Toggle Registry Run apps and Auto-Start services (synced with Windows Task Manager).";
                    case 1: return L"Browse and selectively uninstall individual Microsoft Store / inbox AppX packages.";
                    case 2: return L"Inspect and toggle third-party updater and Windows telemetry scheduled tasks.";
                    case 3: return L"14 one-click repairs for VALORANT VAN-81, Snip & Sketch, Discord clips, GPU/MPO, USB, Defender, Network, Audio & SFC.";
                    case 4: return L"Add custom game executables with per-game priority, standby purge, and background throttle rules.";
                    case 5: return L"GPU shader cache & crash-dump cleaner, live ping & jitter monitor, and top background RAM inspector.";
                    default: return {};
                }
            }
            return {};
        case 40: return L"Applies all recommended safe tweaks in this sub-tab (skips Optional/Advanced tweaks).";
        case 41: return L"Reverts all tweaks in this sub-tab back to your snapshot or Windows defaults.";
        case 42: return L"Immediately flushes stale cached pages from the Windows Standby RAM list into Free RAM.";
        case 43: return L"Runs this targeted one-click repair command and refreshes system tweak states.";
        case 44: return L"Opens Windows System Restore (rstrui.exe) so you can roll back to any saved Restore Point.";
        case 45: return L"Click to dismiss notification.";
        case 46: return L"Re-applies tweaks that Windows Update or system resets silently reverted from your baseline.";
        case 47: return L"Refreshes live timer resolution, free RAM, active power plan, and process count.";
        case 48: return L"Windows Update or system reset reverted applied tweak(s). Click to review and re-apply in Profiles & Backups.";
        case 49: return L"Type a game executable name (for example: eldenring.exe) or use Browse.";
        case 50: return L"Pick a game .exe file from your PC to add a custom auto-profile.";
        case 51: return L"Toggle this rule for the new custom game profile.";
        case 52: return L"Save this custom per-game auto-profile to disk.";
        case 53: return L"Remove this custom per-game auto-profile.";
        case 54: return L"Toggle this rule on the saved custom game profile.";
        case 55: return L"Switch the Dark Slate accent color preset (saved automatically).";
        case 56: return L"Quietly purges standby RAM and cleans stale temp files only when PC is idle for 5+ minutes (never mid-match).";
        case 57: return L"Wipes stale NVIDIA, AMD, and DirectX shader caches plus Windows crash dumps safely.";
        case 58: return L"Select this game server region preset and run a live ICMP ping & jitter test.";
        case 59: return L"Type a custom server IP or hostname (for example: 1.1.1.1) to ping.";
        case 60: return L"Run a 4-sample ICMP ping, jitter, and packet-loss probe against the selected target.";
        case 61: return L"Rescan top non-system background processes sorted by RAM usage.";
        case 62: return L"Lower this background process priority to Below Normal.";
        case 63: return L"Terminate this non-system background process immediately.";
        default: return {};
    }
}

struct ToastAnimState {
    bool visible = false;
    float alpha = 0.0f;
    float slide_offset = 0.0f;  // DIPs to shift downward (0 = settled)
    float remaining_ratio = 0.0f; // 1.0 -> 0.0 countdown bar
};

inline ToastAnimState compute_toast_state(unsigned long long elapsed_ms, unsigned long long duration_ms = 4500ULL) {
    if (duration_ms < 600ULL) duration_ms = 600ULL;
    if (elapsed_ms >= duration_ms) return {};
    constexpr float kInMs = 200.0f;
    constexpr float kOutMs = 350.0f;
    float e = static_cast<float>(elapsed_ms);
    float d = static_cast<float>(duration_ms);
    float alpha = 1.0f;
    float slide = 0.0f;
    if (e < kInMs) {
        float t = e / kInMs;
        float ease = 1.0f - (1.0f - t) * (1.0f - t);
        alpha = ease;
        slide = (1.0f - ease) * 24.0f;
    } else if (e > d - kOutMs) {
        float t = (d - e) / kOutMs;
        alpha = std::clamp(t, 0.0f, 1.0f);
        slide = (1.0f - alpha) * 14.0f;
    }
    float rem = std::clamp(1.0f - (e / d), 0.0f, 1.0f);
    return {true, alpha, slide, rem};
}


// Extracts "v2.5.2" from a GitHub redirect Location like
// "https://github.com/leebayouk/FuckWindowsBai/releases/tag/v2.5.2"
inline std::wstring extract_tag_from_redirect_location(std::wstring_view location) {
    constexpr std::wstring_view marker = L"/releases/tag/";
    size_t pos = location.find(marker);
    if (pos == std::wstring_view::npos) return {};
    pos += marker.size();
    size_t end = pos;
    while (end < location.size() && location[end] != L'?' && location[end] != L'#' &&
           location[end] != L'/' && location[end] != L'\r' && location[end] != L'\n' &&
           location[end] != L' ') {
        ++end;
    }
    return std::wstring(location.substr(pos, end - pos));
}

// 0=info, 1=done (neutral), 2=warning/reboot (amber), 3=error (red)
inline int classify_toast_kind(std::wstring_view msg) {
    std::wstring low;
    low.reserve(msg.size());
    for (wchar_t ch : msg) low.push_back(static_cast<wchar_t>(std::towlower(ch)));

    static constexpr std::wstring_view kErrTokens[] = {
        L"fail", L"error", L"http 4", L"http 5", L"rate limit",
        L"denied", L"invalid", L"offline", L"timed out", L"could not", L"cannot"
    };
    for (auto tok : kErrTokens) {
        if (low.find(tok) != std::wstring::npos) return 3;
    }
    static constexpr std::wstring_view kWarnTokens[] = {
        L"reboot", L"warning", L"caution", L"tamper", L"partial"
    };
    for (auto tok : kWarnTokens) {
        if (low.find(tok) != std::wstring::npos) return 2;
    }
    return 1;
}


inline std::wstring_view service_start_type_label(unsigned long start_type) {
    switch (start_type) {
        case 0UL: return L"Boot";
        case 1UL: return L"System";
        case 2UL: return L"Automatic";
        case 3UL: return L"Manual";
        case 4UL: return L"Disabled";
        default:  return L"Unknown";
    }
}

// Reverse z-order hit test: returns index of topmost (last-drawn) rect containing (x, y), or -1.
inline int find_topmost_hit_index(const std::vector<RectF>& rects, float x, float y) {
    for (int i = static_cast<int>(rects.size()) - 1; i >= 0; --i) {
        const auto& r = rects[static_cast<size_t>(i)];
        if (x >= r.left && x <= r.right && y >= r.top && y <= r.bottom) {
            return i;
        }
    }
    return -1;
}


// Frame-rate-independent exponential smoothing (identical feel at 60 Hz, 144 Hz, 165 Hz, 240 Hz)
inline float exp_smooth(float current, float target, float speed, float dt_sec, float snap_eps = 0.25f) {
    float diff = target - current;
    if (std::fabs(diff) <= snap_eps) return target;
    float dt = std::clamp(dt_sec, 0.0f, 0.05f);
    float alpha = 1.0f - std::exp(-speed * dt);
    float next = current + diff * alpha;
    return (std::fabs(target - next) <= snap_eps) ? target : next;
}

// Snaps a DIP coordinate to the nearest whole physical pixel for crisp 1px borders and text
inline float snap_px(float dip, float dpi) {
    float scale = (dpi > 0.0f) ? (dpi / 96.0f) : 1.0f;
    return std::round(dip * scale) / scale;
}


inline float lerp_float(float a, float b, float t) {
    float c = std::clamp(t, 0.0f, 1.0f);
    return a + (b - a) * c;
}


// 1. Tweak Drift Detector: returns baseline tweak IDs that are no longer applied on the live system
inline std::vector<std::string> compute_drifted_tweak_ids(
    const std::vector<std::string>& baseline_ids,
    const std::vector<std::pair<std::string, bool>>& live_states) {
    std::vector<std::string> drifted;
    for (const auto& bid : baseline_ids) {
        if (bid.empty()) continue;
        bool found_live = false;
        bool is_applied = false;
        for (const auto& [lid, applied] : live_states) {
            if (lid == bid) {
                found_live = true;
                is_applied = applied;
                break;
            }
        }
        if (found_live && !is_applied) {
            drifted.push_back(bid);
        }
    }
    return drifted;
}

// 2. Live Timer Resolution formatter (NtQueryTimerResolution 100-ns ticks -> "0.50 ms")
inline std::wstring format_timer_ms(unsigned long hundred_ns) {
    if (hundred_ns == 0) return L"N/A";
    double ms = static_cast<double>(hundred_ns) / 10000.0;
    unsigned long rounded_hundredths = static_cast<unsigned long>(std::round(ms * 100.0));
    unsigned long whole = rounded_hundredths / 100UL;
    unsigned long frac = rounded_hundredths % 100UL;
    std::wstring fstr = (frac < 10UL ? L"0" : L"") + std::to_wstring(frac);
    return std::to_wstring(whole) + L"." + fstr + L" ms";
}

// 3. Per-Game Auto-Profiles (anti-cheat-safe defaults: never elevates Vanguard/EAC/Ricochet process handles)
struct GameAutoProfile {
    std::wstring_view exe_name;
    std::wstring_view display_name;
    bool high_priority;
    bool purge_standby;
    bool throttle_bg;
    std::wstring_view summary;
};

inline std::optional<GameAutoProfile> lookup_game_auto_profile(std::wstring_view exe) {
    static constexpr GameAutoProfile kProfiles[] = {
        {L"VALORANT-Win64-Shipping.exe",      L"VALORANT",         false, true, true, L"Vanguard-Safe: Standby Purge + BG Throttle"},
        {L"League of Legends.exe",            L"League of Legends",false, true, true, L"Vanguard-Safe: Standby Purge + BG Throttle"},
        {L"cs2.exe",                          L"Counter-Strike 2", true,  true, true, L"High Priority + Standby Purge + BG Throttle"},
        {L"GeometryDash.exe",                 L"Geometry Dash",    true,  true, true, L"High Priority + Standby Purge + BG Throttle"},
        {L"FortniteClient-Win64-Shipping.exe",L"Fortnite",         false, true, true, L"EAC-Safe: Standby Purge + BG Throttle"},
        {L"r5apex.exe",                       L"Apex Legends",     false, true, true, L"EAC-Safe: Standby Purge + BG Throttle"},
        {L"Overwatch.exe",                    L"Overwatch 2",      true,  true, true, L"High Priority + Standby Purge + BG Throttle"},
        {L"dota2.exe",                        L"Dota 2",           true,  true, true, L"High Priority + Standby Purge + BG Throttle"},
        {L"RocketLeague.exe",                 L"Rocket League",    true,  true, true, L"High Priority + Standby Purge + BG Throttle"},
        {L"cod.exe",                          L"Call of Duty",     false, true, true, L"Ricochet-Safe: Standby Purge + BG Throttle"}
    };
    for (const auto& p : kProfiles) {
        if (iequals_wide(exe, p.exe_name)) return p;
    }
    if (is_competitive_game_exe(exe)) {
        return GameAutoProfile{exe, exe, false, true, true, L"Standby Purge + BG Throttle"};
    }
    return std::nullopt;
}

// 4. Keyboard navigation helper: moves selection up (-1) or down (+1) through visible tweak indices
inline int step_list_selection(const std::vector<int>& visible_ids, int current_id, int delta) {
    if (visible_ids.empty()) return -1;
    int pos = -1;
    for (size_t i = 0; i < visible_ids.size(); ++i) {
        if (visible_ids[i] == current_id) {
            pos = static_cast<int>(i);
            break;
        }
    }
    if (pos < 0) {
        return (delta >= 0) ? visible_ids.front() : visible_ids.back();
    }
    int next = std::clamp(pos + delta, 0, static_cast<int>(visible_ids.size()) - 1);
    return visible_ids[static_cast<size_t>(next)];
}


// 5. Draggable slim scrollbar helper: maps pointer Y inside track to target scroll offset
inline float compute_scroll_from_thumb_y(float pointer_y, float drag_offset_y, float track_top,
                                         float track_h, float thumb_h, float max_scroll) {
    if (max_scroll <= 0.0f) return 0.0f;
    float usable = track_h - thumb_h;
    if (usable <= 1.0f) return 0.0f;
    float ratio = std::clamp((pointer_y - drag_offset_y - track_top) / usable, 0.0f, 1.0f);
    return ratio * max_scroll;
}

// 6. Custom Per-Game Auto-Profiles (persisted JSON + normalization)
struct CustomGameProfile {
    std::wstring exe_name;
    bool high_priority = false;
    bool purge_standby = true;
    bool throttle_bg = true;
};

inline std::wstring normalize_game_exe_name(std::wstring_view raw) {
    size_t b = 0;
    size_t e = raw.size();
    while (b < e && (raw[b] == L' ' || raw[b] == L'\t' || raw[b] == L'"')) ++b;
    while (e > b && (raw[e - 1] == L' ' || raw[e - 1] == L'\t' || raw[e - 1] == L'"')) --e;
    if (b >= e) return {};
    std::wstring_view trimmed = raw.substr(b, e - b);
    size_t slash = trimmed.find_last_of(L"\\/");
    if (slash != std::wstring_view::npos) {
        trimmed = trimmed.substr(slash + 1);
    }
    if (trimmed.empty()) return {};
    std::wstring out;
    out.reserve(trimmed.size() + 4);
    for (wchar_t ch : trimmed) {
        if (ch < 32 || ch == L'<' || ch == L'>' || ch == L':' || ch == L'"' ||
            ch == L'/' || ch == L'\\' || ch == L'|' || ch == L'?' || ch == L'*') {
            return {};
        }
        out.push_back(ch);
    }
    if (out.size() < 4 || !iequals_wide(std::wstring_view(out).substr(out.size() - 4), L".exe")) {
        out += L".exe";
    }
    return out;
}

inline std::wstring format_custom_profile_summary(bool high_prio, bool purge_standby, bool throttle_bg) {
    std::wstring s;
    auto add = [&](const wchar_t* part) {
        if (!s.empty()) s += L" + ";
        s += part;
    };
    if (high_prio) add(L"High Priority");
    if (purge_standby) add(L"Standby Purge");
    if (throttle_bg) add(L"BG Throttle");
    return s.empty() ? L"Monitor Only" : s;
}

inline std::string serialize_custom_game_profiles_json(const std::vector<CustomGameProfile>& profiles) {
    std::string out = "{\n  \"game_profiles\": [\n";
    for (size_t i = 0; i < profiles.size(); ++i) {
        const auto& p = profiles[i];
        std::string exe_ascii;
        exe_ascii.reserve(p.exe_name.size());
        for (wchar_t ch : p.exe_name) {
            if (ch >= 32 && ch < 127 && ch != L'"' && ch != L'\\') {
                exe_ascii.push_back(static_cast<char>(ch));
            }
        }
        out += "    {\"exe\": \"" + exe_ascii +
               "\", \"high_priority\": " + (p.high_priority ? "true" : "false") +
               ", \"purge_standby\": " + (p.purge_standby ? "true" : "false") +
               ", \"throttle_bg\": " + (p.throttle_bg ? "true" : "false") + "}";
        if (i + 1 < profiles.size()) out += ",";
        out += "\n";
    }
    out += "  ]\n}\n";
    return out;
}

inline std::vector<CustomGameProfile> parse_custom_game_profiles_json(std::string_view json) {
    std::vector<CustomGameProfile> out;
    size_t pos = json.find("\"game_profiles\"");
    if (pos == std::string_view::npos) return out;
    pos = json.find('[', pos);
    if (pos == std::string_view::npos) return out;

    while (pos < json.size()) {
        size_t obj_start = json.find('{', pos);
        if (obj_start == std::string_view::npos) break;
        size_t obj_end = json.find('}', obj_start);
        if (obj_end == std::string_view::npos) break;
        std::string_view obj = json.substr(obj_start, obj_end - obj_start + 1);

        auto read_str = [&](std::string_view key) -> std::string {
            size_t k = obj.find(key);
            if (k == std::string_view::npos) return {};
            size_t colon = obj.find(':', k + key.size());
            if (colon == std::string_view::npos) return {};
            size_t q1 = obj.find('"', colon + 1);
            if (q1 == std::string_view::npos) return {};
            size_t q2 = obj.find('"', q1 + 1);
            if (q2 == std::string_view::npos) return {};
            return std::string(obj.substr(q1 + 1, q2 - q1 - 1));
        };
        auto read_bool = [&](std::string_view key, bool def_val) -> bool {
            size_t k = obj.find(key);
            if (k == std::string_view::npos) return def_val;
            size_t colon = obj.find(':', k + key.size());
            if (colon == std::string_view::npos) return def_val;
            size_t v = colon + 1;
            while (v < obj.size() && (obj[v] == ' ' || obj[v] == '\t')) ++v;
            if (obj.substr(v, 4) == "true") return true;
            if (obj.substr(v, 5) == "false") return false;
            return def_val;
        };

        std::string exe_s = read_str("\"exe\"");
        std::wstring exe_w(exe_s.begin(), exe_s.end());
        exe_w = normalize_game_exe_name(exe_w);
        if (!exe_w.empty()) {
            CustomGameProfile cp;
            cp.exe_name = std::move(exe_w);
            cp.high_priority = read_bool("\"high_priority\"", false);
            cp.purge_standby = read_bool("\"purge_standby\"", true);
            cp.throttle_bg = read_bool("\"throttle_bg\"", true);
            out.push_back(std::move(cp));
        }
        pos = obj_end + 1;
    }
    return out;
}


// 7. Hardware-Aware Smart Preset: skips tweaks that hurt battery laptops or 8 GB RAM systems
inline bool should_skip_tweak_for_hardware(std::wstring_view tweak_id, bool on_battery, bool low_ram) {
    if (on_battery) {
        if (iequals_wide(tweak_id, L"power_plan") || iequals_wide(tweak_id, L"cpu_deep_idle")) {
            return true;
        }
    }
    if (low_ram) {
        if (iequals_wide(tweak_id, L"mem_compression")) {
            return true;
        }
    }
    return false;
}

// 8. Protected process check for Top Background RAM Inspector (never kill OS, GPU, audio, or anti-cheat)
inline bool is_protected_process_for_kill(std::wstring_view exe) {
    if (exe.empty()) return true;
    static constexpr std::wstring_view kProtectedProcs[] = {
        L"System", L"Registry", L"Idle", L"smss.exe", L"csrss.exe", L"wininit.exe",
        L"winlogon.exe", L"services.exe", L"lsass.exe", L"svchost.exe", L"dwm.exe",
        L"explorer.exe", L"fontdrvhost.exe", L"sihost.exe", L"taskhostw.exe",
        L"ctfmon.exe", L"conhost.exe", L"RuntimeBroker.exe", L"ShellExperienceHost.exe",
        L"StartMenuExperienceHost.exe", L"TextInputHost.exe", L"SearchHost.exe",
        L"MsMpEng.exe", L"NisSrv.exe", L"SecurityHealthService.exe", L"SecurityHealthSystray.exe",
        L"vgc.exe", L"vgtray.exe", L"RiotClientServices.exe", L"EasyAntiCheat.exe",
        L"BEService.exe", L"audiodg.exe", L"WmiPrvSE.exe", L"spoolsv.exe",
        L"NVDisplay.Container.exe", L"nvcontainer.exe", L"RadeonSoftware.exe",
        L"FuckWindowsBai.exe", L"Memory Compression", L"MemCompression"
    };
    for (auto p : kProtectedProcs) {
        if (iequals_wide(exe, p)) return true;
    }
    return false;
}

// 9. Live Ping & Jitter Monitor statistics (samples < 0 represent timeouts)
struct PingStats {
    int sent = 0;
    int received = 0;
    int min_ms = -1;
    int avg_ms = -1;
    int max_ms = -1;
    double jitter_ms = 0.0;
    int loss_pct = 100;
};

inline PingStats compute_ping_stats(const std::vector<int>& samples_ms) {
    PingStats st;
    st.sent = static_cast<int>(samples_ms.size());
    if (samples_ms.empty()) return st;

    int sum = 0;
    int prev = -1;
    int delta_sum = 0;
    int delta_cnt = 0;
    for (int rtt : samples_ms) {
        if (rtt < 0) continue;
        ++st.received;
        sum += rtt;
        if (st.min_ms < 0 || rtt < st.min_ms) st.min_ms = rtt;
        if (st.max_ms < 0 || rtt > st.max_ms) st.max_ms = rtt;
        if (prev >= 0) {
            delta_sum += std::abs(rtt - prev);
            ++delta_cnt;
        }
        prev = rtt;
    }
    if (st.received > 0) {
        st.avg_ms = static_cast<int>(std::round(static_cast<double>(sum) / static_cast<double>(st.received)));
        st.jitter_ms = (delta_cnt > 0) ? (static_cast<double>(delta_sum) / static_cast<double>(delta_cnt)) : 0.0;
    }
    st.loss_pct = static_cast<int>(std::round(
        static_cast<double>(st.sent - st.received) * 100.0 / static_cast<double>(st.sent)));
    return st;
}

// 10. Accent color preset settings serialization (0=Emerald, 1=Steel Blue, 2=Amber, 3=Monochrome)
inline std::string serialize_accent_preset_json(int preset_idx) {
    int clamped = std::clamp(preset_idx, 0, 3);
    return "{\n  \"accent_preset\": " + std::to_string(clamped) + "\n}\n";
}

inline int parse_accent_preset_json(std::string_view json) {
    size_t k = json.find("\"accent_preset\"");
    if (k == std::string_view::npos) return 0;
    size_t colon = json.find(':', k);
    if (colon == std::string_view::npos) return 0;
    size_t v = colon + 1;
    while (v < json.size() && (json[v] == ' ' || json[v] == '\t')) ++v;
    if (v >= json.size() || json[v] < '0' || json[v] > '9') return 0;
    return std::clamp(static_cast<int>(json[v] - '0'), 0, 3);
}

} // namespace maxopt::logic
