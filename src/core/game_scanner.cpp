#include "core/game_scanner.hpp"
#include "core/pure_logic.hpp"
#include "core/win_raii.hpp"
#include "core/live_inspector.hpp"
#include <shellapi.h>

#include <shlobj.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

namespace maxopt {

namespace {
constexpr wchar_t kGpuPrefKey[]  = L"Software\\Microsoft\\DirectX\\UserGpuPreferences";
constexpr wchar_t kIfeoRoot[]    = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\";
constexpr wchar_t kAppCompatKey[]= L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers";

std::string wide_to_utf8_gs(const std::wstring& w) { return str::wide_to_utf8(w); }

std::filesystem::path custom_games_file_path() {
    wchar_t* prog_data = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_ProgramData, 0, nullptr, &prog_data)) && prog_data) {
        std::filesystem::path p = std::filesystem::path(prog_data) / L"FuckWindowsBai" / L"custom_games.txt";
        CoTaskMemFree(prog_data);
        return p;
    }
    return std::filesystem::current_path() / L"custom_games.txt";
}

std::wstring utf8_to_wide(std::string_view s) { return str::utf8_to_wide(s); }

bool is_helper_exe(const std::wstring& name) {
    static constexpr const wchar_t* kSkip[] = {
        L"unins", L"setup", L"redist", L"vcredist", L"dxsetup", L"crash",
        L"report", L"updater", L"launcher", L"unitycrashhandler", L"ue4prereq", L"ueprereq",
        L"easyanticheat", L"battleye", L"vc_redist", L"dotnet", L"ndp"
    };
    for (const wchar_t* s : kSkip) {
        if (logic::contains_ci_wide(name, s)) return true;
    }
    return false;
}

std::filesystem::path find_main_game_exe(const std::filesystem::path& dir) {
    std::error_code ec;
    if (!std::filesystem::exists(dir, ec) || !std::filesystem::is_directory(dir, ec)) return {};
    std::filesystem::path best;
    unsigned long long best_sz = 0;

    auto check_dir = [&](const std::filesystem::path& d, int depth) {
        if (depth > 3) return;
        std::error_code dec;
        for (auto it = std::filesystem::directory_iterator(d, std::filesystem::directory_options::skip_permission_denied, dec);
             !dec && it != std::filesystem::directory_iterator(); it.increment(dec)) {
            std::error_code fec;
            if (it->is_regular_file(fec)) {
                auto p = it->path();
                if (!logic::iequals_wide(p.extension().wstring(), L".exe")) continue;
                std::wstring fn = p.filename().wstring();
                if (is_helper_exe(fn)) continue;
                unsigned long long sz = it->file_size(fec);
                if (!fec && sz > best_sz) {
                    best_sz = sz;
                    best = p;
                }
            }
        }
    };

    check_dir(dir, 0);
    std::error_code top_ec;
    for (const auto& rel : {
            dir / L"game" / L"bin" / L"win64",
            dir / L"bin" / L"win64",
            dir / L"bin" / L"x64",
            dir / L"Binaries" / L"Win64"}) {
        if (std::filesystem::exists(rel, top_ec)) check_dir(rel, 2);
    }
    for (auto& sub : std::filesystem::directory_iterator(dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
        std::error_code sec;
        if (!sub.is_directory(sec)) continue;
        check_dir(sub.path(), 1);
        for (const auto& rel : {
                sub.path() / L"Binaries" / L"Win64",
                sub.path() / L"bin" / L"win64",
                sub.path() / L"bin" / L"x64",
                sub.path() / L"game" / L"bin" / L"win64"}) {
            if (std::filesystem::exists(rel, sec)) check_dir(rel, 2);
        }
    }
    return best;
}

std::string extract_acf_val(std::string_view body, std::string_view key) {
    std::string needle = "\"";
    needle.append(key);
    needle.push_back('"');
    size_t pos = body.find(needle);
    if (pos == std::string_view::npos) return {};
    pos += needle.size();
    while (pos < body.size() && (body[pos] == ' ' || body[pos] == '\t')) ++pos;
    if (pos >= body.size() || body[pos] != '"') return {};
    ++pos;
    size_t end = body.find('"', pos);
    if (end == std::string_view::npos) return {};
    return std::string(body.substr(pos, end - pos));
}

void inspect_game_flags(GameEntry& g) {
    auto pref = reg::read_string(HKEY_CURRENT_USER, kGpuPrefKey, g.exe_path.c_str());
    g.high_perf_gpu = pref.has_value() && logic::has_high_perf_gpu_pref(*pref);

    std::wstring perf_key = std::wstring(kIfeoRoot) + g.exe_name + L"\\PerfOptions";
    auto prio = reg::read_dword(HKEY_LOCAL_MACHINE, perf_key.c_str(), L"CpuPriorityClass");
    g.high_cpu_prio = (prio.has_value() && *prio == 3);

    auto compat = reg::read_string(HKEY_CURRENT_USER, kAppCompatKey, g.exe_path.c_str());
    g.disable_fso = compat.has_value() && logic::has_disable_fso_flag(*compat);

    g.defender_excluded = false;
    if (!g.install_dir.empty()) {
        constexpr wchar_t kDefExclKey[] = L"SOFTWARE\\Microsoft\\Windows Defender\\Exclusions\\Paths";
        if (reg::read_dword(HKEY_LOCAL_MACHINE, kDefExclKey, g.install_dir.c_str()).has_value()) {
            g.defender_excluded = true;
        }
    }
}

bool launch_game_non_elevated(const std::wstring& exe_path, const std::wstring& work_dir) {
    HWND shell_wnd = GetShellWindow();
    if (shell_wnd) {
        DWORD shell_pid = 0;
        GetWindowThreadProcessId(shell_wnd, &shell_pid);
        if (shell_pid != 0) {
            UniqueHandle shell_proc(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, shell_pid));
            HANDLE raw_tok = nullptr;
            if (shell_proc && OpenProcessToken(shell_proc.h, TOKEN_DUPLICATE, &raw_tok)) {
                UniqueHandle shell_tok(raw_tok);
                HANDLE dup_tok = nullptr;
                if (DuplicateTokenEx(shell_tok.h,
                                     TOKEN_ASSIGN_PRIMARY | TOKEN_DUPLICATE | TOKEN_QUERY | TOKEN_ADJUST_DEFAULT | TOKEN_ADJUST_SESSIONID,
                                     nullptr, SecurityImpersonation, TokenPrimary, &dup_tok)) {
                    UniqueHandle user_tok(dup_tok);
                    std::wstring cmd = L"\"" + exe_path + L"\"";
                    STARTUPINFOW si{sizeof(si)};
                    PROCESS_INFORMATION pi{};
                    if (CreateProcessWithTokenW(user_tok.h, LOGON_WITH_PROFILE, nullptr, cmd.data(), 0,
                                                nullptr, work_dir.empty() ? nullptr : work_dir.c_str(), &si, &pi)) {
                        CloseHandle(pi.hProcess);
                        CloseHandle(pi.hThread);
                        return true;
                    }
                }
            }
        }
    }
    HINSTANCE rc = ShellExecuteW(nullptr, L"open", exe_path.c_str(), nullptr,
                                 work_dir.empty() ? nullptr : work_dir.c_str(), SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(rc) > 32;
}
} // namespace

void GameScanner::scan() {
    entries_.clear();
    std::set<std::wstring> seen_exes;

    auto add_game = [&](const std::wstring& name, const std::wstring& launcher, const std::filesystem::path& exe) {
        std::error_code ec;
        if (exe.empty() || !std::filesystem::exists(exe, ec)) return;
        std::wstring norm = exe.lexically_normal().wstring();
        std::wstring low = norm;
        std::transform(low.begin(), low.end(), low.begin(), ::towlower);
        if (!seen_exes.insert(low).second) return;

        GameEntry g;
        g.name = name;
        g.launcher = launcher;
        g.exe_path = norm;
        g.exe_name = exe.filename().wstring();
        g.install_dir = exe.parent_path().lexically_normal().wstring();
        inspect_game_flags(g);
        entries_.push_back(std::move(g));
    };

    auto steam_path = reg::read_string(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Valve\\Steam", L"InstallPath");
    if (!steam_path) steam_path = reg::read_string(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath");
    if (steam_path && !steam_path->empty()) {
        std::vector<std::filesystem::path> libs;
        libs.emplace_back(*steam_path);
        std::filesystem::path vdf = std::filesystem::path(*steam_path) / L"steamapps" / L"libraryfolders.vdf";
        if (std::ifstream in(vdf, std::ios::binary); in) {
            std::ostringstream ss;
            ss << in.rdbuf();
            for (const auto& p : logic::parse_steam_library_paths_vdf(ss.str())) {
                libs.emplace_back(utf8_to_wide(p));
            }
        }
        for (const auto& lib : libs) {
            std::filesystem::path apps = lib / L"steamapps";
            std::error_code ec;
            if (!std::filesystem::exists(apps, ec)) continue;
            for (auto& ent : std::filesystem::directory_iterator(apps, std::filesystem::directory_options::skip_permission_denied, ec)) {
                std::wstring fn = ent.path().filename().wstring();
                if (fn.rfind(L"appmanifest_", 0) != 0 || ent.path().extension() != L".acf") continue;
                std::ifstream in(ent.path(), std::ios::binary);
                if (!in) continue;
                std::ostringstream ss;
                ss << in.rdbuf();
                std::string body = ss.str();
                std::string gname = extract_acf_val(body, "name");
                std::string idir  = extract_acf_val(body, "installdir");
                if (gname.empty() || idir.empty()) continue;
                if (gname.find("Steamworks") != std::string::npos || gname.find("Proton") != std::string::npos) continue;
                auto exe = find_main_game_exe(apps / L"common" / utf8_to_wide(idir));
                add_game(utf8_to_wide(gname), L"Steam", exe);
            }
        }
    }

    wchar_t* prog_data = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_ProgramData, 0, nullptr, &prog_data)) && prog_data) {
        std::filesystem::path pd(prog_data);
        CoTaskMemFree(prog_data);
        std::error_code ec;
        std::filesystem::path epic_dir = pd / L"Epic" / L"EpicGamesLauncher" / L"Data" / L"Manifests";
        if (std::filesystem::exists(epic_dir, ec)) {
            for (auto& ent : std::filesystem::directory_iterator(epic_dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
                if (ent.path().extension() != L".item") continue;
                std::ifstream in(ent.path(), std::ios::binary);
                if (!in) continue;
                std::ostringstream ss;
                ss << in.rdbuf();
                auto info = logic::parse_epic_manifest_info(ss.str());
                if (info.display_name.empty() || info.install_location.empty()) continue;
                std::filesystem::path exe;
                if (!info.launch_executable.empty()) {
                    exe = std::filesystem::path(utf8_to_wide(info.install_location)) / utf8_to_wide(info.launch_executable);
                }
                if (exe.empty() || !std::filesystem::exists(exe, ec)) {
                    exe = find_main_game_exe(utf8_to_wide(info.install_location));
                }
                add_game(utf8_to_wide(info.display_name), L"Epic", exe);
            }
        }
    }

    DWORD mask = GetLogicalDrives();
    for (int d = 0; d < 26; ++d) {
        if ((mask & (1u << d)) == 0) continue;
        std::wstring root;
        root.push_back(static_cast<wchar_t>(L'A' + d));
        root += L":\\";
        if (GetDriveTypeW(root.c_str()) != DRIVE_FIXED) continue;
        std::filesystem::path riot = std::filesystem::path(root) / L"Riot Games";
        std::error_code ec;
        if (!std::filesystem::exists(riot, ec)) continue;
        add_game(L"VALORANT", L"Riot", riot / L"VALORANT" / L"live" / L"ShooterGame" / L"Binaries" / L"Win64" / L"VALORANT-Win64-Shipping.exe");
        add_game(L"League of Legends", L"Riot", riot / L"League of Legends" / L"Game" / L"League of Legends.exe");
    }

    // GOG Galaxy / Standalone registry games
    for (const wchar_t* gog_root : {L"SOFTWARE\\WOW6432Node\\GOG.com\\Games", L"SOFTWARE\\GOG.com\\Games"}) {
        HKEY raw = nullptr;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, gog_root, 0, KEY_ENUMERATE_SUB_KEYS, &raw) != ERROR_SUCCESS) continue;
        UniqueHKey root(raw);
        wchar_t sub[128]{};
        for (DWORD i = 0; ; ++i) {
            DWORD len = 128;
            if (RegEnumKeyExW(root.k, i, sub, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
            std::wstring full = std::wstring(gog_root) + L"\\" + sub;
            auto gname = reg::read_string(HKEY_LOCAL_MACHINE, full.c_str(), L"gameName");
            if (!gname || gname->empty()) continue;
            auto gexe = reg::read_string(HKEY_LOCAL_MACHINE, full.c_str(), L"exe");
            std::filesystem::path exe_p;
            std::error_code gec;
            if (gexe && !gexe->empty() && std::filesystem::exists(*gexe, gec)) {
                exe_p = *gexe;
            } else if (auto gpath = reg::read_string(HKEY_LOCAL_MACHINE, full.c_str(), L"path"); gpath && !gpath->empty()) {
                exe_p = find_main_game_exe(*gpath);
            }
            add_game(*gname, L"GOG", exe_p);
        }
    }

    // XboxGames folders on fixed drives
    for (int d = 0; d < 26; ++d) {
        if ((mask & (1u << d)) == 0) continue;
        std::wstring root;
        root.push_back(static_cast<wchar_t>(L'A' + d));
        root += L":\\";
        if (GetDriveTypeW(root.c_str()) != DRIVE_FIXED) continue;
        std::filesystem::path xbox = std::filesystem::path(root) / L"XboxGames";
        std::error_code xec;
        if (!std::filesystem::exists(xbox, xec)) continue;
        for (auto& ent : std::filesystem::directory_iterator(xbox, std::filesystem::directory_options::skip_permission_denied, xec)) {
            std::error_code sec;
            if (!ent.is_directory(sec)) continue;
            std::filesystem::path content = ent.path() / L"Content";
            auto exe_p = find_main_game_exe(std::filesystem::exists(content, sec) ? content : ent.path());
            add_game(ent.path().filename().wstring(), L"Xbox", exe_p);
        }
    }

    // User-added custom .exe games
    if (std::ifstream in(custom_games_file_path(), std::ios::binary); in) {
        std::string line;
        while (std::getline(in, line)) {
            while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
            if (line.empty()) continue;
            std::filesystem::path p(utf8_to_wide(line));
            add_game(p.stem().wstring(), L"Custom", p);
        }
    }

    std::sort(entries_.begin(), entries_.end(), [](const GameEntry& a, const GameEntry& b) {
        return a.name < b.name;
    });
    for (size_t i = 0; i < entries_.size(); ++i) entries_[i].index = i;
}

bool GameScanner::set_high_perf_gpu(size_t index, bool enable, std::wstring& msg_out) {
    if (index >= entries_.size()) {
        msg_out = L"Game index out of range";
        return false;
    }
    auto& g = entries_[index];
    std::wstring existing = reg::read_string(HKEY_CURRENT_USER, kGpuPrefKey, g.exe_path.c_str()).value_or(L"");
    std::wstring next = logic::build_user_gpu_pref_value(existing, enable);
    LONG rc = next.empty()
        ? reg::delete_value(HKEY_CURRENT_USER, kGpuPrefKey, g.exe_path.c_str())
        : reg::write_string(HKEY_CURRENT_USER, kGpuPrefKey, g.exe_path.c_str(), next);
    if (rc != ERROR_SUCCESS && rc != ERROR_FILE_NOT_FOUND) {
        msg_out = L"Failed to update GPU preference for " + g.name;
        return false;
    }
    g.high_perf_gpu = enable;
    msg_out = g.name + (enable ? L": Windows High Performance GPU enabled" : L": Windows GPU preference reset");
    return true;
}

bool GameScanner::set_high_cpu_priority(size_t index, bool enable, std::wstring& msg_out) {
    if (index >= entries_.size()) {
        msg_out = L"Game index out of range";
        return false;
    }
    auto& g = entries_[index];
    std::wstring perf_key = std::wstring(kIfeoRoot) + g.exe_name + L"\\PerfOptions";
    LONG rc = enable
        ? reg::write_dword(HKEY_LOCAL_MACHINE, perf_key.c_str(), L"CpuPriorityClass", 3)
        : reg::delete_value(HKEY_LOCAL_MACHINE, perf_key.c_str(), L"CpuPriorityClass");
    if (rc != ERROR_SUCCESS && rc != ERROR_FILE_NOT_FOUND) {
        msg_out = L"Failed to update CPU priority for " + g.name;
        return false;
    }
    g.high_cpu_prio = enable;
    msg_out = g.name + (enable ? L": IFEO High CPU Priority enabled" : L": IFEO High CPU Priority removed");
    return true;
}

bool GameScanner::add_custom_game(const std::wstring& exe_path, std::wstring& msg_out) {
    std::error_code ec;
    std::filesystem::path p(exe_path);
    if (exe_path.empty() || !std::filesystem::exists(p, ec) || !std::filesystem::is_regular_file(p, ec)) {
        msg_out = L"Selected game executable was not found";
        return false;
    }
    std::wstring norm = p.lexically_normal().wstring();
    for (const auto& e : entries_) {
        if (logic::iequals_wide(e.exe_path, norm)) {
            msg_out = e.name + L" is already in the Per-Game Optimizer list";
            return true;
        }
    }

    auto cfg = custom_games_file_path();
    std::filesystem::create_directories(cfg.parent_path(), ec);
    if (std::ofstream out(cfg, std::ios::binary | std::ios::app); out) {
        out << wide_to_utf8_gs(norm) << "\n";
    }

    GameEntry g;
    g.name = p.stem().wstring();
    g.launcher = L"Custom";
    g.exe_path = norm;
    g.exe_name = p.filename().wstring();
    g.install_dir = p.parent_path().lexically_normal().wstring();
    inspect_game_flags(g);
    entries_.push_back(std::move(g));
    std::sort(entries_.begin(), entries_.end(), [](const GameEntry& a, const GameEntry& b) {
        return a.name < b.name;
    });
    for (size_t i = 0; i < entries_.size(); ++i) entries_[i].index = i;
    msg_out = L"Added custom game: " + p.stem().wstring();
    return true;
}

bool GameScanner::set_disable_fso(size_t index, bool enable, std::wstring& msg_out) {
    if (index >= entries_.size()) {
        msg_out = L"Game index out of range";
        return false;
    }
    auto& g = entries_[index];
    std::wstring existing = reg::read_string(HKEY_CURRENT_USER, kAppCompatKey, g.exe_path.c_str()).value_or(L"");
    std::wstring next = logic::build_appcompat_fso_value(existing, enable);
    LONG rc = next.empty()
        ? reg::delete_value(HKEY_CURRENT_USER, kAppCompatKey, g.exe_path.c_str())
        : reg::write_string(HKEY_CURRENT_USER, kAppCompatKey, g.exe_path.c_str(), next);
    if (rc != ERROR_SUCCESS && rc != ERROR_FILE_NOT_FOUND) {
        msg_out = L"Failed to update Fullscreen Optimizations flag for " + g.name;
        return false;
    }
    g.disable_fso = enable;
    msg_out = g.name + (enable ? L": Fullscreen Optimizations disabled" : L": Fullscreen Optimizations restored to default");
    return true;
}

bool GameScanner::set_defender_exclusion(size_t index, bool enable, std::wstring& msg_out) {
    if (index >= entries_.size()) {
        msg_out = L"Game index out of range";
        return false;
    }
    auto& g = entries_[index];
    if (g.install_dir.empty()) {
        msg_out = L"Install folder unavailable for " + g.name;
        return false;
    }
    std::wstring esc = logic::ps_escape_single_quoted(g.install_dir);
    std::wstring cmd = enable
        ? (L"Add-MpPreference -ExclusionPath '" + esc + L"' -ErrorAction Stop")
        : (L"Remove-MpPreference -ExclusionPath '" + esc + L"' -ErrorAction Stop");
    bool ok = proc::run_hidden_ps(cmd, 25000);
    if (!ok) {
        msg_out = L"Could not update Defender exclusion for " + g.name + L" (Tamper Protection or third-party AV active)";
        return false;
    }
    g.defender_excluded = enable;
    msg_out = g.name + (enable ? L": Added Windows Defender folder exclusion" : L": Removed Windows Defender folder exclusion");
    return true;
}

bool GameScanner::boost_and_launch(size_t index, std::wstring& msg_out) {
    if (index >= entries_.size()) {
        msg_out = L"Game index out of range";
        return false;
    }
    const auto& g = entries_[index];
    std::error_code ec;
    if (!std::filesystem::exists(g.exe_path, ec)) {
        msg_out = L"Executable not found: " + g.exe_path;
        return false;
    }

    long long freed_mb = purge_standby_ram_quick_mb();
    proc::run_hidden(L"ipconfig.exe /flushdns", 8000);
    auto eco = throttle_background_hogs_ecoqos(g.exe_name);
    bool launched = launch_game_non_elevated(g.exe_path, g.install_dir);

    if (!launched) {
        msg_out = L"Boosted RAM/EcoQoS, but failed to launch " + g.name;
        return false;
    }
    msg_out = L"Boosted & launched " + g.name + L" (Standby +" + std::to_wstring(freed_mb) +
              L" MB, EcoQoS throttled " + std::to_wstring(eco.affected_count) + L" hog(s))";
    return true;
}

} // namespace maxopt
