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
        L"TrustedInstaller", L"RpcSs", L"RpcEptMapper", L"DcomLaunch", L"PlugPlay",
        L"AudioSrv", L"W32Time", L"Winmgmt", L"CDPSvc", L"DeviceAssociationService",
        L"DsmSvc", L"LSM", L"SamSs", L"ProfSvc", L"UserManager", L"Power",
        L"BrokerInfrastructure", L"SystemEventsBroker", L"StateRepository",
        L"CoreMessagingRegistrar", L"Schedule", L"gpsvc", L"nsi", L"Netman", L"Appinfo"
    };
    for (auto p : kProtected) {
        if (iequals_wide(svc, p)) return true;
    }
    // Protect Snip & Sketch, Clipboard History, and Windows Settings -> Devices per-user hosts
    static constexpr std::wstring_view kProtectedPerUser[] = {
        L"CaptureService", L"cbdhsvc", L"DevicesFlowUserSvc", L"CDPUserSvc", L"ConsentUxUserSvc"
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
    // Only disable Memory Compression on 24 GB+ / 32 GB-class systems so 16 GB rigs do not page-thrash in DX12 games
    return total_ram_mb >= 24000ULL;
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

// Main nav: 0=Performance, 1=Debloat, 2=System Tools, 3=Profiles & Backups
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
                case 2: return L"System Tools: Startup Manager, AppX Browser, Scheduled Tasks, 32-Fix Troubleshooter & Monitor (Ctrl+3).";
                case 3: return L"Restore & Presets: System Restore points, rollback snapshots, Drift Detector, and stock Windows reset.";
                case 4: return L"Home: 1-Click Safe Optimization, Game Boost, Lag Reduction, and Cache Clean (Ctrl+1).";
                case 5: return L"Settings: Interface Mode, Accent Color Presets, Auto-Reapply, Updates, and Session Log.";
                default: return {};
            }
        case 4:  return L"Creates a Windows System Restore Point and saves a local JSON rollback snapshot.";
        case 5:  return L"Applies all recommended Vanguard-Safe tweaks at once (automatically skips Optional/Advanced items).";
        case 6:  return L"Reverts all modified tweaks back to your saved snapshot or stock Windows defaults.";
        case 9:  return L"Open detailed guide: exact changes, what happens when enabled/disabled, and safety notes.";
        case 10: return L"Checks GitHub Releases for a newer version of FuckWindowsBai (or installs if available).";
        case 11: return L"About FuckWindowsBai, detected hardware summary, and snapshot/log folder paths.";
        case 12: return L"Close this dialog (Esc).";
        case 15: return L"Disable this startup app or background service (reversible).";
        case 16: return L"Re-enable this startup app or background service.";
        case 17: return L"Disables all non-essential startup apps & services while keeping System / AC items intact.";
        case 18: return L"Re-enables all listed startup apps and services.";
        case 19: return L"Rescan Windows Startup Run keys and background services.";
        case 22: return L"Filter visible tweaks by status (All, Changed, Default, Reboot, or Optional).";
        case 23: return L"Search across all tweaks in every category (shortcut: Ctrl+F, press Esc to clear).";
        case 24: return L"Clear the search box and show all tweaks.";
        case 25: return L"Uninstall this selected Microsoft Store / AppX package.";
        case 26: return L"Rescan installed Microsoft Store / AppX packages.";
        case 27: return L"Disable this scheduled task in Windows Task Scheduler.";
        case 28: return L"Re-enable this scheduled task in Windows Task Scheduler.";
        case 29: return L"Rescan Windows scheduled tasks for updaters and telemetry.";
        case 33: return L"Restart your PC now so pending kernel, GPU, MSI, or service tweaks take effect.";
        case 34: return L"Dismiss the reboot reminder banner (you can reboot manually later).";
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
                    case 3: return L"32 one-click repairs for Settings->Devices crash, VAN-81, EAC/BattlEye, Wi-Fi, VPN, Clock, Game Bar, Webcam/Mic, GPU/MPO, Audio & SFC.";
                    case 4: return L"GPU shader cache & crash-dump cleaner, live ping & jitter monitor, and top background RAM inspector.";
                    case 5: return L"Per-Game Optimizer: Scan Steam, Epic, Riot, GOG, Xbox & Custom games for GPU, CPU & FSO toggles.";
                    default: return {};
                }
            }
            return {};
        case 40: return L"Applies all recommended safe tweaks in this sub-tab (skips Optional/Advanced tweaks).";
        case 41: return L"Reverts all tweaks in this sub-tab back to your snapshot or Windows defaults.";
        case 43: return L"Runs this targeted one-click repair command and refreshes system tweak states.";
        case 44: return L"Opens Windows System Restore (rstrui.exe) so you can roll back to any saved Restore Point.";
        case 45: return L"Click to dismiss notification.";
        case 46: return L"Re-applies tweaks that Windows Update or system resets silently reverted from your baseline.";
        case 47: return L"Refreshes live timer resolution, free RAM, active power plan, and process count.";
        case 48: return L"Windows Update or system reset reverted applied tweak(s). Click to review and re-apply in Profiles & Backups.";
        case 55: return L"Switch the Dark Slate accent color preset (saved automatically).";
        case 57: return L"Wipes stale NVIDIA, AMD, and DirectX shader caches plus Windows crash dumps safely.";
        case 58: return L"Select this game server region preset and run a live ICMP ping & jitter test.";
        case 59: return L"Type a custom server IP or hostname (for example: 1.1.1.1) to ping.";
        case 60: return L"Run a 4-sample ICMP ping, jitter, and packet-loss probe against the selected target.";
        case 61: return L"Rescan top non-system background processes sorted by RAM usage.";
        case 62: return L"Lower this background process priority to Below Normal.";
        case 63: return L"Terminate this non-system background process immediately.";
        case 64: return L"Registers a one-shot Windows logon task (30s delay, Highest privileges) that silently re-applies drifted tweaks and exits immediately.";
        case 65: return L"Automatically re-applies any tweaks Windows reset whenever you open FuckWindowsBai.";
        case 66: return L"Simple Mode hides optional/caution tweaks and shows plain impact tags. Switch to Advanced Mode to see all 70 modules.";
        case 67: return L"Balanced Gaming (Safest): Optimizes Windows while keeping Memory Compression, full IDM download speeds, and stock GPU/DX12 defaults.";
        case 68: return L"Jump straight to the 32-Fix Troubleshooter to repair Settings, anti-cheat, audio, network, or video playback.";
        case 69: return L"Jump straight to System Monitor for GPU shader cache cleaning, live ping/jitter tests, and background RAM inspection.";
        case 70: return L"Filter the 32 one-click repairs by symptom category.";
        case 71: return L"Type a symptom (for example: slow download, settings, audio, van-81) to filter repairs.";
        case 72: return L"Clear the Troubleshooter search text and show all repairs.";
        case 73: return L"Maximize or restore the window.";
        case 74: return L"Applies safe Game Boost tweaks (power plan, MMCSS, raw input, DX11 Flip-Model/VRR) without high VRAM overhead.";
        case 75: return L"Applies safe Lag Reduction tweaks (Modern TCP BBR2/CUBIC + Fastest DNS) while keeping full download speeds.";
        case 76: return L"Switch primary monitor to its highest supported refresh rate at the current resolution.";
        case 77: return L"Dismiss the Before vs After optimization summary.";
        case 78: return L"Register a weekly Windows Scheduled Task to silently clean shader & temp caches (runs --clean and exits).";
        case 79: return L"Scan Steam, Epic, Riot, GOG, Xbox, and Custom libraries for installed game executables.";
        case 80: return L"Toggle Windows High Performance GPU preference (GpuPreference=2) for this game without losing AutoHDR.";
        case 81: return L"Toggle IFEO High CPU Priority (CpuPriorityClass=3) for this game executable.";
        case 82: return L"Click card to expand or collapse inline explanation and safety details.";
        case 83: return L"Enable optional Windows 11 Mica backdrop behind header and sidebar (clean fallback on Windows 10).";
        case 84: return L"Snap UI animations immediately for zero motion (auto-respects Windows animation preference).";
        case 85: return L"Open Quick Command Palette (Ctrl+K) to jump to any tweak, repair, game, or action.";
        case 86: return L"Run or jump directly to this Command Palette item.";
        case 87: return L"Close Quick Command Palette (Esc).";
        case 88: return L"Browse for any standalone or modded game .exe to add to the Per-Game Optimizer.";
        case 89: return L"Toggle per-game Disable Fullscreen Optimizations (AppCompatFlags\\Layers) without affecting other games.";
        case 90: return L"Export your currently applied tweak IDs to a portable JSON profile file.";
        case 91: return L"Import and apply a saved JSON tweak profile (creates a snapshot first if needed).";
        case 92: return L"Open custom_av_names.txt in Notepad to add custom third-party AV/bloat names for removal.";
        case 93: return L"Copy the full session action log to your clipboard.";
        case 94: return L"Open the persistent session.log file directly in Notepad.";
        case 95: return L"Put heavy background hogs (browsers, updaters, launchers) into Below Normal + EcoQoS while sparing Discord, IDM, audio, and anti-cheats.";
        case 96: return L"Restore all EcoQoS-throttled background apps back to Normal CPU priority and full speed.";
        case 97: return L"Purge Standby RAM, flush DNS, and EcoQoS-throttle background hogs while sparing this game (boost only, no auto-launch).";
        case 98: return L"Toggle a Windows Defender folder exclusion for this game install directory to prevent .pak scan stutter.";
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

// 1. Tweak Drift Detector: excludes one-shot maintenance actions & returns baseline tweak IDs no longer applied
inline bool is_drift_trackable_tweak(std::string_view tweak_id) {
    return !tweak_id.empty() &&
           tweak_id != "standby_purge" &&
           tweak_id != "net_stack_reset" &&
           tweak_id != "temp_shader_cleanup" &&
           tweak_id != "daily_app_cache_clean" &&
           tweak_id != "bloatware_av_remove";
}

inline std::vector<std::string> compute_drifted_tweak_ids(
    const std::vector<std::string>& baseline_ids,
    const std::vector<std::pair<std::string, bool>>& live_states) {
    std::vector<std::string> drifted;
    for (const auto& bid : baseline_ids) {
        if (!is_drift_trackable_tweak(bid)) continue;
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

// 7. Hardware-Aware Smart Preset: skips tweaks that hurt battery laptops or 8 GB RAM systems
inline bool should_skip_tweak_for_hardware(std::wstring_view tweak_id, bool on_battery, bool low_ram, bool has_ssd = true) {
    if (on_battery) {
        if (iequals_wide(tweak_id, L"power_plan") || iequals_wide(tweak_id, L"cpu_deep_idle") ||
            iequals_wide(tweak_id, L"cpu_power_deep") || iequals_wide(tweak_id, L"bcd_dynamic_tick")) {
            return true;
        }
    }
    if (low_ram) {
        if (iequals_wide(tweak_id, L"mem_compression") || iequals_wide(tweak_id, L"mem_compression_off") ||
            iequals_wide(tweak_id, L"kernel_io")) {
            return true;
        }
    }
    if (!has_ssd) {
        if (iequals_wide(tweak_id, L"svc_sysmain") || iequals_wide(tweak_id, L"storage_nvme_io")) {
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
        L"vgc.exe", L"vgtray.exe", L"RiotClientServices.exe", L"EasyAntiCheat.exe", L"EasyAntiCheat_EOS.exe",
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

// 11. CLI flag parser (case-insensitive token match for headless --reapply-drifted mode)
inline bool has_cli_flag(std::wstring_view cmd_line, std::wstring_view flag) {
    if (cmd_line.empty() || flag.empty()) return false;
    size_t i = 0;
    const size_t n = cmd_line.size();
    while (i < n) {
        while (i < n && (cmd_line[i] == L' ' || cmd_line[i] == L'\t')) ++i;
        if (i >= n) break;
        size_t start = i;
        if (cmd_line[i] == L'"') {
            ++start;
            ++i;
            while (i < n && cmd_line[i] != L'"') ++i;
            std::wstring_view tok = cmd_line.substr(start, i - start);
            if (iequals_wide(tok, flag)) return true;
            if (i < n && cmd_line[i] == L'"') ++i;
        } else {
            while (i < n && cmd_line[i] != L' ' && cmd_line[i] != L'\t') ++i;
            std::wstring_view tok = cmd_line.substr(start, i - start);
            if (iequals_wide(tok, flag)) return true;
        }
    }
    return false;
}

// 12. UI settings JSON (accent_preset + auto_reapply_on_launch)
inline std::string serialize_ui_settings_json(int preset_idx, bool auto_reapply_on_launch, bool advanced_mode = false) {
    int clamped = std::clamp(preset_idx, 0, 3);
    return "{\n  \"accent_preset\": " + std::to_string(clamped) +
           ",\n  \"auto_reapply_on_launch\": " + (auto_reapply_on_launch ? "true" : "false") +
           ",\n  \"advanced_mode\": " + (advanced_mode ? "true" : "false") + "\n}\n";
}

inline bool parse_advanced_mode_json(std::string_view json) {
    size_t k = json.find("\"advanced_mode\"");
    if (k == std::string_view::npos) return false;
    size_t colon = json.find(':', k);
    if (colon == std::string_view::npos) return false;
    size_t v = colon + 1;
    while (v < json.size() && (json[v] == ' ' || json[v] == '\t')) ++v;
    return json.substr(v, 4) == "true";
}

inline bool parse_auto_reapply_json(std::string_view json) {
    size_t k = json.find("\"auto_reapply_on_launch\"");
    if (k == std::string_view::npos) return false;
    size_t colon = json.find(':', k);
    if (colon == std::string_view::npos) return false;
    size_t v = colon + 1;
    while (v < json.size() && (json[v] == ' ' || json[v] == '\t')) ++v;
    return json.substr(v, 4) == "true";
}


// 13. Scheduled Task path joining & schtasks.exe argument builder (for SYSTEM fallback)
inline std::wstring join_task_path(std::wstring_view folder, std::wstring_view name) {
    if (name.empty()) return {};
    std::wstring out;
    if (folder.empty() || folder == L"\\") {
        out = L"\\";
    } else {
        if (folder.front() != L'\\') out.push_back(L'\\');
        out.append(folder);
        if (out.back() != L'\\') out.push_back(L'\\');
    }
    if (name.front() == L'\\') name.remove_prefix(1);
    out.append(name);
    return out;
}

inline std::wstring build_schtasks_toggle_args(std::wstring_view folder, std::wstring_view name, bool enable) {
    std::wstring full = join_task_path(folder, name);
    if (full.empty()) return {};
    std::wstring safe;
    safe.reserve(full.size());
    for (wchar_t ch : full) {
        if (ch != L'"' && ch >= 32) safe.push_back(ch);
    }
    return L"/Change /TN \"" + safe + L"\" " + (enable ? L"/Enable" : L"/Disable");
}


// 14. Smooth UI animation & completion feedback math (v3.1.0)
inline float ease_out_cubic(float t) {
    float c = std::clamp(t, 0.0f, 1.0f);
    float inv = 1.0f - c;
    return 1.0f - inv * inv * inv;
}

inline float ease_out_quint(float t) {
    float c = std::clamp(t, 0.0f, 1.0f);
    float inv = 1.0f - c;
    float inv2 = inv * inv;
    return 1.0f - inv2 * inv2 * inv;
}

inline float ease_out_back(float t, float overshoot = 1.25f) {
    float c = std::clamp(t, 0.0f, 1.0f);
    float u = c - 1.0f;
    return 1.0f + (overshoot + 1.0f) * u * u * u + overshoot * u * u;
}

struct SpringState {
    float value = 0.0f;
    float velocity = 0.0f;
};

// Semi-implicit critically/slightly underdamped spring integrator (frame-rate independent 60-240Hz)
inline bool spring_step(SpringState& s, float target, float stiffness, float damping, float dt_sec, float eps = 0.002f) {
    float dt = std::clamp(dt_sec, 0.0f, 0.033f);
    if (dt <= 0.0f) return std::fabs(target - s.value) > eps || std::fabs(s.velocity) > eps;
    float accel = (target - s.value) * stiffness - s.velocity * damping;
    s.velocity += accel * dt;
    s.value += s.velocity * dt;
    if (std::fabs(target - s.value) <= eps && std::fabs(s.velocity) <= eps * 8.0f) {
        s.value = target;
        s.velocity = 0.0f;
        return false;
    }
    return true;
}

inline float compute_view_transition_offset(float t, float max_offset_px = 12.0f) {
    return (1.0f - ease_out_quint(t)) * std::max(0.0f, max_offset_px);
}

// Per-card staggered entrance offset (px) for silky cascading list/card reveals
inline float compute_staggered_entrance(float view_t, int slot_index, float max_offset_px = 14.0f) {
    int clamped_slot = std::clamp(slot_index, 0, 7);
    float delay = static_cast<float>(clamped_slot) * 0.075f;
    float span = std::max(0.25f, 1.0f - delay);
    float local_t = std::clamp((view_t - delay) / span, 0.0f, 1.0f);
    return (1.0f - ease_out_quint(local_t)) * std::max(0.0f, max_offset_px);
}

struct CompletionSweep {
    bool active = false;
    float sweep_pos = 0.0f;    // 0.0 -> 1.0 across card width
    float sweep_alpha = 0.0f;  // fades out as sweep finishes
    float border_alpha = 0.0f; // smooth border glow decay
};

inline CompletionSweep compute_completion_sweep(double elapsed_ms, double duration_ms = 1100.0) {
    CompletionSweep out;
    if (elapsed_ms < 0.0 || duration_ms <= 0.0 || elapsed_ms >= duration_ms) return out;
    out.active = true;
    float norm = static_cast<float>(elapsed_ms / duration_ms);
    float sweep_t = std::clamp(norm / 0.65f, 0.0f, 1.0f);
    out.sweep_pos = ease_out_cubic(sweep_t);
    out.sweep_alpha = (sweep_t < 1.0f) ? (1.0f - sweep_t) * 0.42f : 0.0f;
    out.border_alpha = 1.0f - ease_out_cubic(norm);
    return out;
}

struct CheckmarkProgress {
    float leg1 = 0.0f; // short downward stroke [0..1]
    float leg2 = 0.0f; // long upward stroke [0..1]
};

inline CheckmarkProgress compute_checkmark_segments(float progress) {
    float p = std::clamp(progress, 0.0f, 1.0f);
    constexpr float kSplit = 0.38f;
    if (p <= kSplit) {
        return {ease_out_cubic(p / kSplit), 0.0f};
    }
    return {1.0f, ease_out_cubic((p - kSplit) / (1.0f - kSplit))};
}

struct ClickPulseState {
    bool active = false;
    float expand_px = 0.0f;
    float alpha = 0.0f;
};

inline ClickPulseState compute_click_pulse(double elapsed_ms, double duration_ms = 360.0) {
    ClickPulseState out;
    if (elapsed_ms < 0.0 || duration_ms <= 0.0 || elapsed_ms >= duration_ms) return out;
    out.active = true;
    float t = static_cast<float>(elapsed_ms / duration_ms);
    float e = ease_out_quint(t);
    out.expand_px = e * 9.0f;
    out.alpha = (1.0f - e) * 0.60f;
    return out;
}


// 15. Goal-Based Balanced Gaming Preset filter (keeps Memory Compression, full IDM speeds & stock DX12/GPU defaults)
inline bool should_skip_tweak_for_balanced_preset(std::wstring_view tweak_id) {
    static constexpr std::wstring_view kCompetitiveOnly[] = {
        L"nic_latency", L"net_rsc_lso", L"net_rss_multicore", L"net_ndu_afd_udp",
        L"mem_compression_off", L"mem_compression", L"kernel_io",
        L"amd_gpu", L"amd_driver_latency", L"nvidia_gpu_tune", L"nvidia_driver_latency",
        L"gpu_latency", L"bcd_dynamic_tick", L"msi_mode",
        L"custom_os_proc_strip", L"svchost_split", L"svc_wsearch", L"irq_cpu_affinity"
    };
    for (auto id : kCompetitiveOnly) {
        if (iequals_wide(tweak_id, id)) return true;
    }
    return false;
}

// 16. Plain-English impact tag for tweak cards in Simple Mode
inline std::wstring_view tweak_impact_tag(int category_int, std::wstring_view tweak_id) {
    if (contains_ci_wide(tweak_id, L"dns") || contains_ci_wide(tweak_id, L"net_") ||
        contains_ci_wide(tweak_id, L"nic_") || contains_ci_wide(tweak_id, L"tcp_")) {
        return L"Lower Ping";
    }
    if (contains_ci_wide(tweak_id, L"ram") || contains_ci_wide(tweak_id, L"mem_") ||
        contains_ci_wide(tweak_id, L"standby") || contains_ci_wide(tweak_id, L"svchost") ||
        contains_ci_wide(tweak_id, L"cache") || contains_ci_wide(tweak_id, L"cleanup")) {
        return L"Saves RAM";
    }
    switch (category_int) {
        case 0: return L"+FPS / Latency";
        case 1: return L"+FPS / Input";
        case 2: return L"Lower Ping";
        case 3: return L"Saves RAM";
        case 4: return L"Cleaner OS";
        case 5: return L"Fewer Procs";
        case 6: return L"Less CPU";
        case 7: return L"App Speed";
        default: return L"Optimize";
    }
}

// 17. Plain-English one-line summary under Performance & Debloat sub-tabs
inline std::wstring_view subtab_plain_summary(int main_nav, int sub_tab) {
    if (main_nav == 0) {
        switch (sub_tab) {
            case 0: return L"CPU & Kernel: Boosts frame pacing and CPU responsiveness. Tip: Skip Kernel I/O if heavy DX12 games max out RAM.";
            case 1: return L"GPU & Input: Lowers display and mouse latency. Tip: Revert GPU/AMD overrides if a DX12 game hits 100% VRAM.";
            case 2: return L"Network: Lowers online game ping. Note: Disabling RSC/LSO and TcpAckFrequency can reduce IDM bulk download speeds.";
            case 3: return L"Memory & Storage: Frees standby RAM and trims SSDs. Tip: Keep Memory Compression ON if you play heavy DX12 games.";
            default: return {};
        }
    }
    if (main_nav == 1) {
        switch (sub_tab) {
            case 0: return L"MS Apps & Shell: Strips preinstalled bloat, Copilot, and Windows ads while keeping Settings, Snip & Sketch, and Store safe.";
            case 1: return L"Services & Tasks: Cuts idle background processes safely without breaking Riot Vanguard, EAC, Audio, or Settings -> Devices.";
            case 2: return L"Defender & Updates: Adds safe gaming exclusions to stop Defender scans mid-match (full disablers are hidden in Simple Mode).";
            case 3: return L"Daily Apps: Stops Discord, Steam, Spotify, and launchers from wasting RAM in the background while keeping clips working.";
            default: return {};
        }
    }
    return {};
}

// 18. Troubleshooter symptom category classifier & filter
// Filter modes: 0=All, 1=Games & Anti-Cheat, 2=Internet & Downloads, 3=Windows & Settings, 4=Audio, USB & GPU
inline int repair_category_for_id(std::wstring_view id) {
    if (iequals_wide(id, L"fix_vanguard_anticheat") || iequals_wide(id, L"fix_eac_battleye_anticheat") ||
        iequals_wide(id, L"fix_steam_riot_epic_launchers") || iequals_wide(id, L"fix_store_xbox") ||
        iequals_wide(id, L"fix_xbox_gamebar_capture") || iequals_wide(id, L"fix_discord_spotify_video") ||
        iequals_wide(id, L"fix_memory_pagefile_crash") || iequals_wide(id, L"fix_dx12_framegen_amd")) {
        return 1; // Games & Anti-Cheat
    }
    if (iequals_wide(id, L"fix_network") || iequals_wide(id, L"fix_wifi_hotspot") ||
        iequals_wide(id, L"fix_vpn_firewall_lan") || iequals_wide(id, L"fix_clock_time_sync") ||
        iequals_wide(id, L"fix_onedrive_cloud")) {
        return 2; // Internet & Downloads
    }
    if (iequals_wide(id, L"fix_audio") || iequals_wide(id, L"fix_gpu_display") ||
        iequals_wide(id, L"fix_usb_input") || iequals_wide(id, L"fix_webcam_mic_privacy") ||
        iequals_wide(id, L"fix_mouse_keyboard_accel") || iequals_wide(id, L"fix_disk_storage_nvme")) {
        return 4; // Audio, USB & GPU
    }
    return 3; // Windows & Settings (default)
}

inline bool matches_repair_filter(std::wstring_view id, std::wstring_view title,
                                  std::wstring_view symptom, std::wstring_view fix_detail,
                                  int filter_cat, std::wstring_view query) {
    if (filter_cat > 0 && repair_category_for_id(id) != filter_cat) return false;
    if (!query.empty()) {
        if (!contains_ci_wide(title, query) &&
            !contains_ci_wide(symptom, query) &&
            !contains_ci_wide(fix_detail, query) &&
            !contains_ci_wide(id, query)) {
            return false;
        }
    }
    return true;
}


// 19. Semicolon-delimited key=value helpers (for DirectXUserGlobalSettings: SwapEffectUpgradeEnable=1;VRROptimizeEnable=1;)
inline std::optional<std::wstring> read_semicolon_kv(std::wstring_view raw, std::wstring_view key) {
    size_t pos = 0;
    while (pos < raw.size()) {
        size_t semi = raw.find(L';', pos);
        std::wstring_view seg = (semi == std::wstring_view::npos) ? raw.substr(pos) : raw.substr(pos, semi - pos);
        size_t eq = seg.find(L'=');
        if (eq != std::wstring_view::npos) {
            std::wstring_view k = seg.substr(0, eq);
            while (!k.empty() && (k.front() == L' ' || k.front() == L'\t')) k.remove_prefix(1);
            while (!k.empty() && (k.back() == L' ' || k.back() == L'\t')) k.remove_suffix(1);
            if (iequals_wide(k, key)) {
                std::wstring_view v = seg.substr(eq + 1);
                while (!v.empty() && (v.front() == L' ' || v.front() == L'\t')) v.remove_prefix(1);
                while (!v.empty() && (v.back() == L' ' || v.back() == L'\t')) v.remove_suffix(1);
                return std::wstring(v);
            }
        }
        if (semi == std::wstring_view::npos) break;
        pos = semi + 1;
    }
    return std::nullopt;
}

inline std::wstring patch_semicolon_kv(std::wstring_view raw, std::wstring_view key, std::wstring_view val) {
    std::wstring out;
    bool replaced = false;
    size_t pos = 0;
    while (pos < raw.size()) {
        size_t semi = raw.find(L';', pos);
        std::wstring_view seg = (semi == std::wstring_view::npos) ? raw.substr(pos) : raw.substr(pos, semi - pos);
        size_t eq = seg.find(L'=');
        if (eq != std::wstring_view::npos) {
            std::wstring_view k = seg.substr(0, eq);
            while (!k.empty() && (k.front() == L' ' || k.front() == L'\t')) k.remove_prefix(1);
            while (!k.empty() && (k.back() == L' ' || k.back() == L'\t')) k.remove_suffix(1);
            if (iequals_wide(k, key)) {
                if (!replaced) {
                    out.append(key);
                    out.push_back(L'=');
                    out.append(val);
                    out.push_back(L';');
                    replaced = true;
                }
            } else if (!seg.empty()) {
                out.append(seg);
                out.push_back(L';');
            }
        }
        if (semi == std::wstring_view::npos) break;
        pos = semi + 1;
    }
    if (!replaced) {
        out.append(key);
        out.push_back(L'=');
        out.append(val);
        out.push_back(L';');
    }
    return out;
}


// 20. Safe 1-Click Home Card Preset Selectors (v3.4.0)
inline bool is_safe_game_boost_tweak(std::wstring_view tweak_id) {
    return iequals_wide(tweak_id, L"power_plan") ||
           iequals_wide(tweak_id, L"mmcss_games") ||
           iequals_wide(tweak_id, L"input_latency") ||
           iequals_wide(tweak_id, L"dx_windowed_vrr") ||
           iequals_wide(tweak_id, L"win_responsiveness");
}

inline bool is_safe_lag_reduction_tweak(std::wstring_view tweak_id) {
    return iequals_wide(tweak_id, L"net_tcp_bbr_cubic") ||
           iequals_wide(tweak_id, L"dns_benchmark_switch") ||
           iequals_wide(tweak_id, L"tcp_qos");
}


// 21. Steam VDF, Epic Manifest, GPU Preference, Drive Health & Anti-Cheat Helpers (v3.7.0)
inline std::vector<std::string> parse_steam_library_paths_vdf(std::string_view vdf_body) {
    std::vector<std::string> paths;
    size_t pos = 0;
    while (pos < vdf_body.size()) {
        size_t kq = vdf_body.find("\"path\"", pos);
        if (kq == std::string_view::npos) break;
        pos = kq + 6;
        while (pos < vdf_body.size() && (vdf_body[pos] == ' ' || vdf_body[pos] == '\t')) ++pos;
        if (pos >= vdf_body.size() || vdf_body[pos] != '"') continue;
        ++pos;
        std::string raw;
        while (pos < vdf_body.size() && vdf_body[pos] != '"') {
            if (vdf_body[pos] == '\\' && pos + 1 < vdf_body.size() && vdf_body[pos + 1] == '\\') {
                raw.push_back('\\');
                pos += 2;
            } else {
                raw.push_back(vdf_body[pos]);
                ++pos;
            }
        }
        if (!raw.empty() && std::find(paths.begin(), paths.end(), raw) == paths.end()) {
            paths.push_back(std::move(raw));
        }
    }
    return paths;
}

struct EpicManifestInfo {
    std::string display_name;
    std::string install_location;
    std::string launch_executable;
};

inline EpicManifestInfo parse_epic_manifest_info(std::string_view json_body) {
    EpicManifestInfo out;
    out.display_name      = extract_json_string(json_body, "DisplayName");
    out.install_location  = extract_json_string(json_body, "InstallLocation");
    out.launch_executable = extract_json_string(json_body, "LaunchExecutable");
    auto unescape_bs = [](std::string& s) {
        std::string r;
        r.reserve(s.size());
        for (size_t i = 0; i < s.size(); ++i) {
            if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == '\\') {
                r.push_back('\\');
                ++i;
            } else {
                r.push_back(s[i]);
            }
        }
        s = std::move(r);
    };
    unescape_bs(out.install_location);
    unescape_bs(out.launch_executable);
    return out;
}

inline bool has_high_perf_gpu_pref(std::wstring_view val) {
    return contains_ci_wide(val, L"GpuPreference=2");
}

inline std::wstring build_user_gpu_pref_value(std::wstring_view existing_val, bool enable_high_perf) {
    std::vector<std::wstring> tokens;
    size_t start = 0;
    while (start < existing_val.size()) {
        size_t semi = existing_val.find(L';', start);
        std::wstring_view part = (semi == std::wstring_view::npos)
            ? existing_val.substr(start)
            : existing_val.substr(start, semi - start);
        while (!part.empty() && (part.front() == L' ' || part.front() == L'\t')) part.remove_prefix(1);
        while (!part.empty() && (part.back() == L' ' || part.back() == L'\t')) part.remove_suffix(1);
        if (!part.empty() && !contains_ci_wide(part, L"GpuPreference=")) {
            tokens.emplace_back(part);
        }
        if (semi == std::wstring_view::npos) break;
        start = semi + 1;
    }
    if (enable_high_perf) {
        tokens.push_back(L"GpuPreference=2");
    }
    std::wstring out;
    for (const auto& t : tokens) {
        out += t;
        out += L';';
    }
    return out;
}

inline int compute_drive_free_pct(unsigned long long free_bytes, unsigned long long total_bytes) {
    if (total_bytes == 0) return 100;
    unsigned long long pct = (free_bytes * 100ULL) / total_bytes;
    return static_cast<int>(std::min(pct, 100ULL));
}

inline bool is_game_drive_low_space(unsigned long long free_bytes, unsigned long long total_bytes) {
    if (total_bytes == 0) return false;
    return compute_drive_free_pct(free_bytes, total_bytes) < 15;
}

inline std::wstring anti_cheat_conflict_warning(std::wstring_view tweak_id,
                                                bool has_vanguard, bool has_faceit, bool has_eac) {
    if (!has_vanguard && !has_faceit && !has_eac) return {};
    if (iequals_wide(tweak_id, L"vbs_hvci_off")) {
        if (has_vanguard && has_faceit) return L"Detected Riot Vanguard & FACEIT: disabling HVCI/VBS may block launching on Windows 11.";
        if (has_vanguard) return L"Detected Riot Vanguard: disabling HVCI/VBS may trigger VAN9005 / block VALORANT on Windows 11.";
        if (has_faceit)   return L"Detected FACEIT Anti-Cheat: disabling HVCI/VBS may block FACEIT AC on Windows 11.";
    }
    if (iequals_wide(tweak_id, L"bcd_dynamic_tick") && (has_vanguard || has_faceit)) {
        return L"Detected kernel anti-cheat: modifying BCD clock/dynamic tick can cause anti-cheat or frametime issues on some systems.";
    }
    if (iequals_wide(tweak_id, L"cpu_mitigations_off") && (has_vanguard || has_faceit || has_eac)) {
        return L"Detected kernel anti-cheat: disabling CPU mitigations lowers kernel security; keep off unless benchmarking.";
    }
    return {};
}


// 22. Full UI Settings (Window Geometry, Mica, Reduced Motion), Command Palette Scoring,
//     Sparkline Normalization & Batch Progress Formatting (v3.8.0)
struct UiSettingsData {
    int accent_preset = 0;
    bool auto_reapply_on_launch = false;
    bool advanced_mode = false;
    bool mica_backdrop = false;
    bool reduced_motion = false;
    bool has_reduced_motion = false;
    int win_x = -32000;
    int win_y = -32000;
    int win_w = 0;
    int win_h = 0;
    bool win_maximized = false;
};

inline bool parse_bool_field_json(std::string_view json, std::string_view key, bool default_val, bool* found_out = nullptr) {
    std::string needle = "\"";
    needle.append(key);
    needle.push_back('"');
    size_t k = json.find(needle);
    if (k == std::string_view::npos) {
        if (found_out) *found_out = false;
        return default_val;
    }
    size_t colon = json.find(':', k + needle.size());
    if (colon == std::string_view::npos) {
        if (found_out) *found_out = false;
        return default_val;
    }
    size_t v = colon + 1;
    while (v < json.size() && (json[v] == ' ' || json[v] == '\t')) ++v;
    if (json.substr(v, 4) == "true") {
        if (found_out) *found_out = true;
        return true;
    }
    if (json.substr(v, 5) == "false") {
        if (found_out) *found_out = true;
        return false;
    }
    if (found_out) *found_out = false;
    return default_val;
}

inline int parse_int_field_json(std::string_view json, std::string_view key, int default_val) {
    std::string needle = "\"";
    needle.append(key);
    needle.push_back('"');
    size_t k = json.find(needle);
    if (k == std::string_view::npos) return default_val;
    size_t colon = json.find(':', k + needle.size());
    if (colon == std::string_view::npos) return default_val;
    size_t v = colon + 1;
    while (v < json.size() && (json[v] == ' ' || json[v] == '\t')) ++v;
    bool neg = false;
    if (v < json.size() && json[v] == '-') { neg = true; ++v; }
    if (v >= json.size() || json[v] < '0' || json[v] > '9') return default_val;
    long long acc = 0;
    while (v < json.size() && json[v] >= '0' && json[v] <= '9') {
        acc = acc * 10 + (json[v] - '0');
        if (acc > 1000000LL) break;
        ++v;
    }
    return static_cast<int>(neg ? -acc : acc);
}

inline std::string serialize_ui_settings_full_json(const UiSettingsData& s) {
    int clamped = std::clamp(s.accent_preset, 0, 3);
    std::string out = "{\n";
    out += "  \"accent_preset\": " + std::to_string(clamped) + ",\n";
    out += "  \"auto_reapply_on_launch\": " + std::string(s.auto_reapply_on_launch ? "true" : "false") + ",\n";
    out += "  \"advanced_mode\": " + std::string(s.advanced_mode ? "true" : "false") + ",\n";
    out += "  \"mica_backdrop\": " + std::string(s.mica_backdrop ? "true" : "false") + ",\n";
    if (s.has_reduced_motion) {
        out += "  \"reduced_motion\": " + std::string(s.reduced_motion ? "true" : "false") + ",\n";
    }
    out += "  \"win_x\": " + std::to_string(s.win_x) + ",\n";
    out += "  \"win_y\": " + std::to_string(s.win_y) + ",\n";
    out += "  \"win_w\": " + std::to_string(s.win_w) + ",\n";
    out += "  \"win_h\": " + std::to_string(s.win_h) + ",\n";
    out += "  \"win_maximized\": " + std::string(s.win_maximized ? "true" : "false") + "\n";
    out += "}\n";
    return out;
}

inline UiSettingsData parse_ui_settings_full_json(std::string_view json) {
    UiSettingsData s;
    s.accent_preset          = parse_accent_preset_json(json);
    s.auto_reapply_on_launch = parse_auto_reapply_json(json);
    s.advanced_mode          = parse_advanced_mode_json(json);
    s.mica_backdrop          = parse_bool_field_json(json, "mica_backdrop", false);
    s.reduced_motion         = parse_bool_field_json(json, "reduced_motion", false, &s.has_reduced_motion);
    s.win_x                  = parse_int_field_json(json, "win_x", -32000);
    s.win_y                  = parse_int_field_json(json, "win_y", -32000);
    s.win_w                  = parse_int_field_json(json, "win_w", 0);
    s.win_h                  = parse_int_field_json(json, "win_h", 0);
    s.win_maximized          = parse_bool_field_json(json, "win_maximized", false);
    return s;
}

struct ClampedWindowRect {
    int x = 0;
    int y = 0;
    int w = 1280;
    int h = 800;
};

inline ClampedWindowRect clamp_window_rect(int x, int y, int w, int h,
                                           int work_l, int work_t, int work_r, int work_b,
                                           int min_w, int min_h) {
    int max_w = std::max(min_w, work_r - work_l);
    int max_h = std::max(min_h, work_b - work_t);
    int cw = (w > 0) ? std::clamp(w, min_w, max_w) : std::min(1280, max_w);
    int ch = (h > 0) ? std::clamp(h, min_h, max_h) : std::min(800, max_h);
    int cx = (x <= -30000) ? (work_l + (max_w - cw) / 2) : std::clamp(x, work_l, std::max(work_l, work_r - cw));
    int cy = (y <= -30000) ? (work_t + (max_h - ch) / 2) : std::clamp(y, work_t, std::max(work_t, work_b - ch));
    return {cx, cy, cw, ch};
}

inline std::vector<float> normalize_sparkline_samples(const std::vector<float>& samples,
                                                      float floor_min = 0.0f,
                                                      float min_span = 10.0f) {
    std::vector<float> out;
    if (samples.empty()) return out;
    float lo = floor_min;
    float hi = floor_min + std::max(1.0f, min_span);
    for (float v : samples) {
        if (v < lo) lo = v;
        if (v > hi) hi = v;
    }
    float span = std::max(1.0f, hi - lo);
    out.reserve(samples.size());
    for (float v : samples) {
        out.push_back(std::clamp((v - lo) / span, 0.0f, 1.0f));
    }
    return out;
}

inline int score_command_match(std::wstring_view query, std::wstring_view title, std::wstring_view detail) {
    if (query.empty()) return 10;
    auto to_low = [](wchar_t ch) -> wchar_t {
        return (ch >= L'A' && ch <= L'Z') ? static_cast<wchar_t>(ch - L'A' + L'a') : ch;
    };
    auto find_ci = [&](std::wstring_view hay, std::wstring_view ned) -> size_t {
        if (ned.empty() || ned.size() > hay.size()) return std::wstring_view::npos;
        for (size_t i = 0; i + ned.size() <= hay.size(); ++i) {
            bool ok = true;
            for (size_t j = 0; j < ned.size(); ++j) {
                if (to_low(hay[i + j]) != to_low(ned[j])) { ok = false; break; }
            }
            if (ok) return i;
        }
        return std::wstring_view::npos;
    };

    size_t tp = find_ci(title, query);
    if (tp == 0) return 100;
    if (tp != std::wstring_view::npos) {
        bool word_start = (title[tp - 1] == L' ' || title[tp - 1] == L'-' || title[tp - 1] == L'(' || title[tp - 1] == L'/');
        return word_start ? 80 : 60;
    }
    if (find_ci(detail, query) != std::wstring_view::npos) return 35;
    return 0;
}

inline std::wstring format_batch_progress_label(size_t current, size_t total, std::wstring_view step_name) {
    if (total == 0) return std::wstring(step_name);
    size_t clamped_cur = std::min(current, total);
    std::wstring out = std::to_wstring(clamped_cur) + L"/" + std::to_wstring(total);
    if (!step_name.empty()) {
        out += L" - ";
        if (step_name.size() > 34) {
            out.append(step_name.substr(0, 31));
            out += L"...";
        } else {
            out.append(step_name);
        }
    }
    return out;
}

// 35. Binary hex serialization for REG_BINARY snapshots
inline std::string bytes_to_hex(const std::vector<uint8_t>& bytes) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (uint8_t b : bytes) {
        out.push_back(kHex[(b >> 4) & 0x0F]);
        out.push_back(kHex[b & 0x0F]);
    }
    return out;
}

inline std::vector<uint8_t> hex_to_bytes(std::string_view hex) {
    auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
        if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
        return -1;
    };
    std::vector<uint8_t> out;
    if (hex.size() < 2 || (hex.size() % 2) != 0) return out;
    out.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        int hi = nibble(hex[i]);
        int lo = nibble(hex[i + 1]);
        if (hi < 0 || lo < 0) {
            out.clear();
            return out;
        }
        out.push_back(static_cast<uint8_t>((hi << 4) | lo));
    }
    return out;
}

// 36. RAM tier badge aligned with 24 GB+ Memory Compression guard
inline std::wstring format_ram_tier_badge(unsigned long long total_ram_mb) {
    if (total_ram_mb < 10000ULL) return L"8 GB Class";
    if (total_ram_mb < 24000ULL) return L"16 GB Class";
    return L"32 GB+ RAM";
}

// 37. Per-game Fullscreen Optimizations (AppCompatFlags\Layers) token helpers
inline bool has_disable_fso_flag(std::wstring_view layer_val) {
    size_t i = 0;
    while (i < layer_val.size()) {
        while (i < layer_val.size() && (layer_val[i] == L' ' || layer_val[i] == L'\t')) ++i;
        size_t start = i;
        while (i < layer_val.size() && layer_val[i] != L' ' && layer_val[i] != L'\t') ++i;
        if (i > start && iequals_wide(layer_val.substr(start, i - start), L"DISABLEDXMAXIMIZEDWINDOWEDMODE")) {
            return true;
        }
    }
    return false;
}

inline std::wstring build_appcompat_fso_value(std::wstring_view existing, bool disable_fso) {
    std::vector<std::wstring> tokens;
    bool had_tilde = false;
    size_t i = 0;
    while (i < existing.size()) {
        while (i < existing.size() && (existing[i] == L' ' || existing[i] == L'\t')) ++i;
        size_t start = i;
        while (i < existing.size() && existing[i] != L' ' && existing[i] != L'\t') ++i;
        if (i > start) {
            std::wstring_view tok = existing.substr(start, i - start);
            if (tok == L"~") {
                had_tilde = true;
            } else if (!iequals_wide(tok, L"DISABLEDXMAXIMIZEDWINDOWEDMODE")) {
                tokens.emplace_back(tok);
            }
        }
    }
    if (disable_fso) {
        tokens.emplace_back(L"DISABLEDXMAXIMIZEDWINDOWEDMODE");
    }
    if (tokens.empty()) return {};
    std::wstring out = (had_tilde || disable_fso) ? L"~" : L"";
    for (const auto& t : tokens) {
        if (!out.empty()) out.push_back(L' ');
        out += t;
    }
    return out;
}

// 38. Boot-safe PCIe MSI filter (blocks legacy USB EHCI/OHCI/UHCI & Microsoft Basic Display)
inline bool is_safe_msi_pci_device(std::wstring_view device_desc, std::wstring_view service_name) {
    static constexpr std::wstring_view kUnsafeServices[] = {
        L"usbehci", L"usbohci", L"usbuhci", L"BasicDisplay", L"VgaSave"
    };
    for (auto s : kUnsafeServices) {
        if (iequals_wide(service_name, s)) return false;
    }
    static constexpr std::wstring_view kUnsafeTokens[] = {
        L"EHCI", L"OHCI", L"UHCI", L"Enhanced Host Controller",
        L"OpenHCD", L"Universal Host Controller", L"Microsoft Basic Display"
    };
    for (auto tok : kUnsafeTokens) {
        if (contains_ci_wide(device_desc, tok)) return false;
    }
    return true;
}

// 39. Bloatware third-party AV detection & safe MSI uninstall normalization
inline bool is_bloatware_av_name(std::wstring_view display_name) {
    if (display_name.empty()) return false;
    // Strictly protect Microsoft / Windows Security & anti-cheat software
    static constexpr std::wstring_view kSafeTokens[] = {
        L"Windows Defender", L"Microsoft Defender", L"Windows Security",
        L"Riot Vanguard", L"Easy Anti-Cheat", L"BattlEye", L"Steam", L"AMD", L"NVIDIA"
    };
    for (auto s : kSafeTokens) {
        if (contains_ci_wide(display_name, s)) return false;
    }

    static constexpr std::wstring_view kBloatAvTokens[] = {
        L"360 Total Security", L"360 Security", L"Qihoo 360", L"360Safe", L"360 Extreme", L"360 Browser",
        L"McAfee", L"WebAdvisor", L"Norton 360", L"Norton Security", L"NortonLifeLock",
        L"Avast Free", L"Avast Antivirus", L"Avast One", L"Avast Cleanup", L"Avast Secure Browser",
        L"AVG AntiVirus", L"AVG TuneUp", L"AVG Secure Browser",
        L"Avira", L"Kaspersky", L"Bitdefender", L"BullGuard", L"Webroot", L"Trend Micro",
        L"Panda Dome", L"Panda Security", L"Comodo", L"K7 Total Security", L"Quick Heal",
        L"IObit Malware Fighter", L"Advanced SystemCare", L"CCleaner", L"PC App Store",
        L"Driver Booster", L"Driver Easy", L"OneSafe", L"PC Matic", L"Total Defense", L"ZoneAlarm",
        L"ByteFence", L"RAV Antivirus", L"RAV Endpoint", L"SAntivirus", L"Segurazo",
        L"TotalAV", L"PC Protect", L"Scanguard"
    };
    for (auto tok : kBloatAvTokens) {
        if (contains_ci_wide(display_name, tok)) return true;
    }
    return false;
}

inline bool matches_custom_av_name(std::wstring_view display_name, const std::vector<std::wstring>& custom_tokens) {
    if (display_name.empty() || custom_tokens.empty()) return false;
    static constexpr std::wstring_view kProtected[] = {
        L"Windows Defender", L"Microsoft Defender", L"Windows Security",
        L"Riot Vanguard", L"Easy Anti-Cheat", L"BattlEye"
    };
    for (auto p : kProtected) {
        if (contains_ci_wide(display_name, p)) return false;
    }
    for (const auto& tok : custom_tokens) {
        if (!tok.empty() && contains_ci_wide(display_name, tok)) return true;
    }
    return false;
}

inline std::wstring normalize_av_uninstall_cmd(std::wstring_view raw_cmd) {
    std::wstring cmd(raw_cmd);
    while (!cmd.empty() && (cmd.front() == L' ' || cmd.front() == L'\t')) cmd.erase(cmd.begin());
    while (!cmd.empty() && (cmd.back() == L' ' || cmd.back() == L'\t')) cmd.pop_back();
    if (cmd.empty()) return {};

    if (contains_ci_wide(cmd, L"msiexec")) {
        // Convert /I{GUID} or /i {GUID} into /X{GUID} for uninstall
        for (size_t i = 0; i + 1 < cmd.size(); ++i) {
            if ((cmd[i] == L'/' || cmd[i] == L'-') && (cmd[i + 1] == L'I' || cmd[i + 1] == L'i')) {
                bool before_ok = (i == 0 || cmd[i - 1] == L' ' || cmd[i - 1] == L'\t');
                bool after_ok = (i + 2 == cmd.size() || cmd[i + 2] == L' ' || cmd[i + 2] == L'{' || cmd[i + 2] == L'"');
                if (before_ok && after_ok) {
                    cmd[i + 1] = L'X';
                    break;
                }
            }
        }
        if (!contains_ci_wide(cmd, L"/qn") && !contains_ci_wide(cmd, L"/quiet") && !contains_ci_wide(cmd, L"/passive")) {
            cmd += L" /qn";
        }
        if (!contains_ci_wide(cmd, L"/norestart")) {
            cmd += L" /norestart";
        }
    }
    return cmd;
}

// 40. Fast native AppX PackageFullName matcher (avoids PowerShell cold-boot in inspect())
inline bool appx_full_name_matches_package(std::wstring_view full_name, std::wstring_view pkg_name) {
    if (pkg_name.empty() || full_name.size() <= pkg_name.size()) return false;
    if (!iequals_wide(full_name.substr(0, pkg_name.size()), pkg_name)) return false;
    return full_name[pkg_name.size()] == L'_';
}

// 41. GitHub Release SHA256SUMS.txt asset lookup & checksum parser (v3.9.2)
inline std::string find_sha256sums_download_url(std::string_view body) {
    size_t pos = 0;
    while (true) {
        size_t found = body.find("\"browser_download_url\"", pos);
        if (found == std::string_view::npos) break;
        std::string url = extract_json_string(body, "browser_download_url", found);
        if (ends_with_ci(url, "SHA256SUMS.txt")) return url;
        pos = found + 22;
    }
    return {};
}

inline std::string parse_expected_sha256_for_asset(std::string_view sums_text, std::string_view asset_name) {
    auto is_hex64 = [](std::string_view s) {
        if (s.size() != 64) return false;
        for (char c : s) {
            bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
            if (!ok) return false;
        }
        return true;
    };
    auto to_upper = [](std::string_view s) {
        std::string out;
        out.reserve(s.size());
        for (char c : s) {
            out.push_back((c >= 'a' && c <= 'f') ? static_cast<char>(c - 'a' + 'A') : c);
        }
        return out;
    };

    if (sums_text.size() >= 3 &&
        static_cast<unsigned char>(sums_text[0]) == 0xEF &&
        static_cast<unsigned char>(sums_text[1]) == 0xBB &&
        static_cast<unsigned char>(sums_text[2]) == 0xBF) {
        sums_text.remove_prefix(3);
    }

    std::string fallback_hash;
    size_t pos = 0;
    while (pos < sums_text.size()) {
        size_t nl = sums_text.find('\n', pos);
        std::string_view line = (nl == std::string_view::npos)
            ? sums_text.substr(pos)
            : sums_text.substr(pos, nl - pos);
        pos = (nl == std::string_view::npos) ? sums_text.size() : (nl + 1);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.remove_suffix(1);
        while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) line.remove_prefix(1);
        if (line.size() < 64) continue;

        std::string_view hash_part = line.substr(0, 64);
        if (!is_hex64(hash_part)) continue;
        std::string upper = to_upper(hash_part);

        std::string_view rest = line.substr(64);
        while (!rest.empty() && (rest.front() == ' ' || rest.front() == '\t' || rest.front() == '*')) rest.remove_prefix(1);
        if (fallback_hash.empty()) fallback_hash = upper;

        if (!asset_name.empty() && !rest.empty()) {
            if (ends_with_ci(rest, asset_name)) return upper;
        }
    }
    return fallback_hash;
}

// 42. Sanitized text append for Ctrl+V clipboard paste in custom Direct2D inputs (v3.9.3)
inline void append_sanitized_input(std::wstring& dst, std::wstring_view pasted, size_t max_len, bool allow_space) {
    const wchar_t min_ch = allow_space ? L' ' : L'!';
    for (wchar_t ch : pasted) {
        if (dst.size() >= max_len) break;
        if (ch == L'\r' || ch == L'\n') break;
        if (ch >= min_ch && ch < 127) {
            dst.push_back(ch);
        }
    }
}

// 43. Safe EcoQoS Background Hog Classifier (v3.9.4 Game Booster)
inline bool is_ecoqos_throttle_target(std::wstring_view exe_name, std::wstring_view exclude_exe = {}) {
    if (exe_name.empty()) return false;
    if (!exclude_exe.empty() && iequals_wide(exe_name, exclude_exe)) return false;
    if (is_protected_process_for_kill(exe_name)) return false;

    static constexpr std::wstring_view kNeverThrottle[] = {
        L"Discord.exe", L"DiscordPTB.exe", L"DiscordCanary.exe",
        L"IDMan.exe", L"IEMonitor.exe",
        L"RecBai.exe", L"obs64.exe", L"obs32.exe", L"GamesBai.exe",
        L"TslGame.exe", L"VALORANT-Win64-Shipping.exe", L"cs2.exe", L"dota2.exe",
        L"FortniteClient-Win64-Shipping.exe", L"r5apex.exe", L"Overwatch.exe",
        L"cod.exe", L"RainbowSix.exe", L"League of Legends.exe",
        L"faceitclient.exe", L"BEService.exe", L"BEDaisy.exe"
    };
    for (auto safe : kNeverThrottle) {
        if (iequals_wide(exe_name, safe)) return false;
    }

    static constexpr std::wstring_view kHogTargets[] = {
        L"chrome.exe", L"msedge.exe", L"msedgewebview2.exe", L"brave.exe",
        L"firefox.exe", L"opera.exe", L"opera_gx.exe", L"vivaldi.exe",
        L"steamwebhelper.exe", L"EpicWebHelper.exe", L"EpicGamesLauncher.exe",
        L"Spotify.exe", L"OneDrive.exe", L"Teams.exe", L"ms-teams.exe",
        L"SearchIndexer.exe", L"PhoneExperienceHost.exe", L"Widgets.exe", L"WidgetService.exe",
        L"AdobeCollabSync.exe", L"CCXProcess.exe", L"Creative Cloud.exe",
        L"OfficeClickToRun.exe", L"GoogleUpdate.exe", L"MicrosoftEdgeUpdate.exe",
        L"RiotClientUx.exe", L"RiotClientUxRender.exe", L"Battle.net.exe"
    };
    for (auto hog : kHogTargets) {
        if (iequals_wide(exe_name, hog)) return true;
    }
    return false;
}

// 44. Tooltip dwell-delay & fade-in helper (prevents noisy instant popups while moving cursor)
inline float compute_tooltip_alpha(double dwell_ms, double delay_ms = 380.0, double fade_ms = 120.0) {
    if (dwell_ms < delay_ms || fade_ms <= 0.0) return 0.0f;
    double t = (dwell_ms - delay_ms) / fade_ms;
    return static_cast<float>(std::clamp(t, 0.0, 1.0));
}

// 45. Virtual / VPN network adapter filter (prevents NIC/NetBT tweaks from touching virtual interfaces)
inline bool is_virtual_or_vpn_adapter(std::wstring_view description, std::wstring_view friendly_name) {
    static constexpr std::wstring_view kVirtualTokens[] = {
        L"Hyper-V", L"vEthernet", L"WSL", L"VMware", L"VirtualBox",
        L"TAP-Windows", L"Wintun", L"WireGuard", L"Tailscale", L"ZeroTier",
        L"CloudflareWARP", L"WARP", L"Radmin", L"Hamachi", L"OpenVPN",
        L"Loopback", L"Virtual Adapter", L"KM-TEST", L"Bluetooth Device (Personal Area Network)"
    };
    for (auto tok : kVirtualTokens) {
        if (contains_ci_wide(description, tok) || contains_ci_wide(friendly_name, tok)) {
            return true;
        }
    }
    return false;
}

// 46. Pure-C++ SMBIOS Type 17 (Memory Device) parser for XMP/EXPO & Dual-Channel bottleneck checks (v4.1.0)
struct SmbiosRamInfo {
    unsigned int populated_dimms = 0;
    unsigned int speed_mts = 0;        // Configured speed (falls back to rated speed if 0)
    unsigned int memory_type = 0;      // SMBIOS Type 17 Memory Type (0x1A=DDR4, 0x22=DDR5, 0x18=DDR3)
    bool xmp_likely_off = false;
    bool single_channel = false;
};

inline SmbiosRamInfo parse_smbios_ram_info(const unsigned char* raw_table, size_t len) {
    SmbiosRamInfo out;
    if (!raw_table || len < 12) return out;

    // RawSMBIOSData header: 8 bytes (Used20CallingMethod, Major, Minor, DmiRev, DWORD Length)
    auto rd16 = [&](size_t off) -> unsigned int {
        return static_cast<unsigned int>(raw_table[off]) |
               (static_cast<unsigned int>(raw_table[off + 1]) << 8);
    };
    auto rd32 = [&](size_t off) -> unsigned int {
        return static_cast<unsigned int>(raw_table[off]) |
               (static_cast<unsigned int>(raw_table[off + 1]) << 8) |
               (static_cast<unsigned int>(raw_table[off + 2]) << 16) |
               (static_cast<unsigned int>(raw_table[off + 3]) << 24);
    };

    size_t table_len = rd32(4);
    size_t pos = 8;
    size_t end = std::min(len, pos + table_len);

    while (pos + 4 <= end) {
        unsigned char type = raw_table[pos];
        unsigned char slen = raw_table[pos + 1];
        if (slen < 4 || pos + slen > end) break;

        if (type == 17 && slen >= 27) { // Memory Device
            unsigned int size_field = rd16(pos + 0x0C);
            bool populated = (size_field != 0 && size_field != 0xFFFF);
            if (populated) {
                ++out.populated_dimms;
                unsigned int mtype = raw_table[pos + 0x12];
                if (out.memory_type == 0 && mtype != 0 && mtype != 2) out.memory_type = mtype;

                unsigned int rated_spd = rd16(pos + 0x15);
                unsigned int cfg_spd = (slen >= 0x22) ? rd16(pos + 0x20) : 0;
                // SMBIOS 3.3+ extended configured speed when cfg_spd == 0xFFFF
                if (cfg_spd == 0xFFFF && slen >= 0x5C) {
                    cfg_spd = rd32(pos + 0x58);
                }
                unsigned int eff = (cfg_spd > 0 && cfg_spd < 20000) ? cfg_spd
                                 : ((rated_spd > 0 && rated_spd < 20000) ? rated_spd : 0);
                if (eff > 0 && (out.speed_mts == 0 || eff < out.speed_mts)) {
                    out.speed_mts = eff;
                }
            }
        } else if (type == 127) {
            break; // End-of-table marker
        }

        // Advance past formatted area + double-NUL string terminator
        pos += slen;
        while (pos + 1 < end && !(raw_table[pos] == 0 && raw_table[pos + 1] == 0)) {
            ++pos;
        }
        pos += 2;
    }

    out.single_channel = (out.populated_dimms == 1);
    if (out.speed_mts > 0) {
        // DDR4 stock JEDEC fallback is 2133 MT/s; DDR5 stock JEDEC fallback is 4800 MT/s
        if (out.memory_type == 0x1A && out.speed_mts <= 2133) out.xmp_likely_off = true;
        else if (out.memory_type == 0x22 && out.speed_mts <= 4800) out.xmp_likely_off = true;
    }
    return out;
}

inline std::wstring format_smbios_ram_summary(const SmbiosRamInfo& info) {
    if (info.populated_dimms == 0) return L"Unknown RAM topology";
    std::wstring gen;
    if (info.memory_type == 0x22) gen = L"DDR5 ";
    else if (info.memory_type == 0x1A) gen = L"DDR4 ";
    else if (info.memory_type == 0x18) gen = L"DDR3 ";

    std::wstring ch = (info.populated_dimms == 1)
        ? L"1x DIMM (Single-Ch!)"
        : (std::to_wstring(info.populated_dimms) + L"x DIMM");
    std::wstring spd = (info.speed_mts > 0)
        ? (L" @ " + std::to_wstring(info.speed_mts) + L" MT/s")
        : L"";
    std::wstring warn = info.xmp_likely_off ? L" [Check XMP/EXPO]" : L"";
    return gen + ch + spd + warn;
}

} // namespace maxopt::logic
