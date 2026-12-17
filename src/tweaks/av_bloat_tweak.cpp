#include "tweaks/av_bloat_tweak.hpp"
#include "core/pure_logic.hpp"
#include "core/service_util.hpp"
#include "core/win_raii.hpp"

#include <shlobj.h>
#include <filesystem>
#include <fstream>
#include <set>
#include <vector>

namespace maxopt {

namespace {
struct DetectedAv {
    std::wstring name;
    std::wstring uninstall_cmd;
};

std::filesystem::path fwb_program_data_dir() {
    wchar_t* prog_data = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_ProgramData, 0, nullptr, &prog_data)) && prog_data) {
        std::filesystem::path p = std::filesystem::path(prog_data) / L"FuckWindowsBai";
        CoTaskMemFree(prog_data);
        return p;
    }
    return std::filesystem::current_path();
}

std::vector<std::wstring> load_custom_av_tokens() {
    std::vector<std::wstring> out;
    auto cfg = fwb_program_data_dir() / L"custom_av_names.txt";
    std::ifstream in(cfg, std::ios::binary);
    if (!in) return out;
    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
        size_t s = 0;
        while (s < line.size() && (line[s] == ' ' || line[s] == '\t')) ++s;
        if (s >= line.size() || line[s] == '#') continue;
        std::string trimmed = line.substr(s);
        int sz = MultiByteToWideChar(CP_UTF8, 0, trimmed.data(), static_cast<int>(trimmed.size()), nullptr, 0);
        if (sz > 0) {
            std::wstring w(static_cast<size_t>(sz), L'\0');
            MultiByteToWideChar(CP_UTF8, 0, trimmed.data(), static_cast<int>(trimmed.size()), w.data(), sz);
            out.push_back(std::move(w));
        }
    }
    return out;
}

void scan_uninstall_hive(HKEY root, const wchar_t* subkey, const std::vector<std::wstring>& custom_tokens,
                         std::vector<DetectedAv>& out, std::set<std::wstring>& seen) {
    HKEY raw = nullptr;
    if (RegOpenKeyExW(root, subkey, 0, KEY_ENUMERATE_SUB_KEYS, &raw) != ERROR_SUCCESS) return;
    UniqueHKey key(raw);

    wchar_t name_buf[256]{};
    for (DWORD i = 0; ; ++i) {
        DWORD len = 256;
        if (RegEnumKeyExW(key.k, i, name_buf, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        std::wstring full = std::wstring(subkey) + L"\\" + name_buf;
        auto disp = reg::read_string(root, full.c_str(), L"DisplayName");
        if (!disp || disp->empty()) continue;
        if (!logic::is_bloatware_av_name(*disp) && !logic::matches_custom_av_name(*disp, custom_tokens)) continue;

        auto quiet = reg::read_string(root, full.c_str(), L"QuietUninstallString");
        auto uninst = reg::read_string(root, full.c_str(), L"UninstallString");
        std::wstring cmd = (quiet && !quiet->empty()) ? *quiet : (uninst ? *uninst : L"");

        std::wstring dedup = *disp;
        if (!seen.insert(dedup).second) continue;
        out.push_back({std::move(*disp), logic::normalize_av_uninstall_cmd(cmd)});
    }
}

std::vector<std::filesystem::path> existing_360_dirs() {
    std::vector<std::filesystem::path> found;
    const wchar_t* candidates[] = {
        L"C:\\Program Files (x86)\\360",
        L"C:\\Program Files\\360",
        L"C:\\ProgramData\\360Safe"
    };
    std::error_code ec;
    for (const wchar_t* p : candidates) {
        if (std::filesystem::exists(p, ec)) found.emplace_back(p);
    }
    return found;
}

std::vector<DetectedAv> detect_bloatware_avs() {
    std::vector<DetectedAv> found;
    std::set<std::wstring> seen;
    auto custom_tokens = load_custom_av_tokens();
    scan_uninstall_hive(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall", custom_tokens, found, seen);
    scan_uninstall_hive(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall", custom_tokens, found, seen);
    scan_uninstall_hive(HKEY_CURRENT_USER,  L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall", custom_tokens, found, seen);

    // Fallback check if 360 Total Security hid its Uninstall registry entry
    bool has_360 = false;
    for (const auto& av : found) {
        if (logic::contains_ci_wide(av.name, L"360")) { has_360 = true; break; }
    }
    if (!has_360) {
        std::error_code ec;
        const wchar_t* fallback_uninst[] = {
            L"C:\\Program Files (x86)\\360\\Total Security\\Uninstall.exe",
            L"C:\\Program Files\\360\\Total Security\\Uninstall.exe"
        };
        for (const wchar_t* u : fallback_uninst) {
            if (std::filesystem::exists(u, ec)) {
                found.push_back({L"360 Total Security", std::wstring(L"\"") + u + L"\""});
                has_360 = true;
                break;
            }
        }
        if (!has_360 && !existing_360_dirs().empty()) {
            found.push_back({L"360 Total Security (remnants)", L""});
        }
    }
    return found;
}

bool run_uninstaller_cmd(const std::wstring& cmdline, DWORD timeout_ms = 180000) {
    if (cmdline.empty()) return false;
    std::wstring cmd = cmdline;
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    UniqueHandle hp(pi.hProcess), ht(pi.hThread);
    DWORD wait_rc = WaitForSingleObject(hp.h, timeout_ms);
    if (wait_rc == WAIT_TIMEOUT) return false;
    DWORD code = 1;
    GetExitCodeProcess(hp.h, &code);
    return code == 0 || code == 3010;
}

size_t clean_bloat_av_run_keys() {
    size_t removed = 0;
    struct RunLoc { HKEY root; const wchar_t* sub; };
    const RunLoc locs[] = {
        {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run"},
        {HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Run"},
        {HKEY_CURRENT_USER,  L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run"}
    };
    for (const auto& loc : locs) {
        HKEY raw = nullptr;
        if (RegOpenKeyExW(loc.root, loc.sub, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &raw) != ERROR_SUCCESS) continue;
        UniqueHKey key(raw);

        std::vector<std::wstring> to_del;
        wchar_t vname[256]{};
        wchar_t vdata[1024]{};
        for (DWORD i = 0; ; ++i) {
            DWORD vlen = 256;
            DWORD dbytes = sizeof(vdata);
            DWORD type = 0;
            LONG rc = RegEnumValueW(key.k, i, vname, &vlen, nullptr, &type, reinterpret_cast<BYTE*>(vdata), &dbytes);
            if (rc != ERROR_SUCCESS) break;
            std::wstring name_s(vname, vlen);
            std::wstring data_s;
            if (type == REG_SZ || type == REG_EXPAND_SZ) {
                data_s.assign(vdata, dbytes / sizeof(wchar_t));
                while (!data_s.empty() && data_s.back() == L'\0') data_s.pop_back();
            }
            if (logic::is_bloatware_av_name(name_s) || logic::is_bloatware_av_name(data_s) ||
                logic::contains_ci_wide(data_s, L"\\360\\Total Security\\") ||
                logic::contains_ci_wide(data_s, L"\\360Safe\\")) {
                to_del.push_back(std::move(name_s));
            }
        }
        for (const auto& n : to_del) {
            if (RegDeleteValueW(key.k, n.c_str()) == ERROR_SUCCESS) ++removed;
        }
    }
    return removed;
}

std::wstring write_360_safemode_helper_script() {
    std::filesystem::path dir = fwb_program_data_dir();
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    auto script = dir / L"remove_360_safemode.ps1";
    std::ofstream out(script, std::ios::binary | std::ios::trunc);
    if (!out) return {};
    out << "# Run this script as Administrator inside Windows Safe Mode if 360 Self-Protection blocked removal\n"
        << "$svcs = @('QHActiveDefense','360rp','360AvFlt','360netmon','360Box64','360AntiHacker','360SelfProtection','360FsFlt','360Camera')\n"
        << "foreach ($s in $svcs) {\n"
        << "  sc.exe stop $s 2>$null | Out-Null\n"
        << "  sc.exe delete $s 2>$null | Out-Null\n"
        << "}\n"
        << "$dirs = @('C:\\Program Files (x86)\\360','C:\\Program Files\\360','C:\\ProgramData\\360Safe')\n"
        << "foreach ($d in $dirs) {\n"
        << "  if (Test-Path $d) { Remove-Item -LiteralPath $d -Recurse -Force -ErrorAction SilentlyContinue }\n"
        << "}\n"
        << "Remove-ItemProperty -Path 'HKLM:\\SOFTWARE\\Policies\\Microsoft\\Windows Defender' -Name 'DisableAntiSpyware','DisableAntiVirus' -ErrorAction SilentlyContinue\n"
        << "Write-Host '360 Safe Mode cleanup finished. Reboot back to Normal Windows.'\n";
    out.close();

    auto bat = dir / L"run_360_safemode_cleanup.bat";
    std::ofstream bout(bat, std::ios::binary | std::ios::trunc);
    if (bout) {
        bout << "@echo off\r\n"
             << "powershell.exe -NoProfile -ExecutionPolicy Bypass -File \"%~dp0remove_360_safemode.ps1\"\r\n"
             << "pause\r\n";
    }
    return bat.wstring();
}
} // namespace

TweakState BloatwareAvRemoverTweak::inspect(std::wstring& detail_out) {
    auto found = detect_bloatware_avs();
    if (found.empty()) {
        detail_out = L"No bloatware antivirus detected (Windows Security clean)";
        return TweakState::Applied;
    }
    std::wstring names;
    for (size_t i = 0; i < found.size() && i < 3; ++i) {
        if (i > 0) names += L", ";
        names += found[i].name;
    }
    if (found.size() > 3) names += L" ...";
    detail_out = L"Detected " + std::to_wstring(found.size()) + L" bloatware AV(s): " + names;
    return TweakState::Default;
}

TweakResult BloatwareAvRemoverTweak::apply(SnapshotManager&) {
    auto found = detect_bloatware_avs();
    if (found.empty()) {
        return {true, false, L"No bloatware antivirus detected on this PC"};
    }

    size_t uninstalled = 0;
    for (const auto& av : found) {
        if (!av.uninstall_cmd.empty() && run_uninstaller_cmd(av.uninstall_cmd)) {
            ++uninstalled;
        }
    }

    size_t run_cleaned = clean_bloat_av_run_keys();

    // Best-effort cleanup of leftover 360 folders & non-protected services after uninstaller finishes
    size_t dirs_removed = 0;
    bool self_protected = false;
    for (const auto& d : existing_360_dirs()) {
        std::error_code ec;
        std::filesystem::remove_all(d, ec);
        if (!std::filesystem::exists(d, ec)) {
            ++dirs_removed;
        } else {
            self_protected = true;
        }
    }

    // Ensure Windows Defender is not left blocked after removing third-party AV
    reg::delete_value(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender", L"DisableAntiSpyware");
    reg::delete_value(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender", L"DisableAntiVirus");

    std::wstring msg = L"Processed " + std::to_wstring(found.size()) + L" bloatware AV(s): " +
                       std::to_wstring(uninstalled) + L" uninstaller(s) completed, " +
                       std::to_wstring(run_cleaned) + L" startup key(s) & " +
                       std::to_wstring(dirs_removed) + L" folder(s) cleaned";

    if (self_protected) {
        std::wstring script = write_360_safemode_helper_script();
        msg += L". 360 Self-Protection locked remaining files: disable Self-Protection in 360 or run " +
               script + L" in Safe Mode, then reboot.";
    } else {
        msg += L" (reboot recommended so Windows Security takes over cleanly)";
    }
    return {true, true, msg};
}

TweakResult BloatwareAvRemoverTweak::revert(SnapshotManager&) {
    return {true, false, L"Uninstalled bloatware AVs are not reinstalled; Windows Security protects your PC by default"};
}

} // namespace maxopt
