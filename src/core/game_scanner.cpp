#include "core/game_scanner.hpp"
#include "core/pure_logic.hpp"
#include "core/win_raii.hpp"

#include <shlobj.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

namespace maxopt {

namespace {
constexpr wchar_t kGpuPrefKey[] = L"Software\\Microsoft\\DirectX\\UserGpuPreferences";
constexpr wchar_t kIfeoRoot[]   = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\";

std::wstring utf8_to_wide(std::string_view s) {
    if (s.empty()) return {};
    int sz = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (sz <= 0) return {};
    std::wstring out(static_cast<size_t>(sz), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), sz);
    return out;
}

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
    for (auto& sub : std::filesystem::directory_iterator(dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
        std::error_code sec;
        if (!sub.is_directory(sec)) continue;
        check_dir(sub.path(), 1);
        std::filesystem::path bin64 = sub.path() / L"Binaries" / L"Win64";
        if (std::filesystem::exists(bin64, sec)) check_dir(bin64, 2);
        std::filesystem::path win64 = sub.path() / L"bin" / L"win64";
        if (std::filesystem::exists(win64, sec)) check_dir(win64, 2);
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

} // namespace maxopt
