#include "core/updater.hpp"
#include "core/version.hpp"
#include "core/win_raii.hpp"

#include <winhttp.h>
#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <vector>

namespace maxopt {

namespace {
struct UniqueWinHttp {
    HINTERNET h = nullptr;
    UniqueWinHttp() = default;
    explicit UniqueWinHttp(HINTERNET handle) : h(handle) {}
    ~UniqueWinHttp() { if (h) WinHttpCloseHandle(h); }
    UniqueWinHttp(const UniqueWinHttp&) = delete;
    UniqueWinHttp& operator=(const UniqueWinHttp&) = delete;
    explicit operator bool() const { return h != nullptr; }
};

std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    int sz = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring out(static_cast<size_t>(sz), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), sz);
    return out;
}

std::string extract_json_string(const std::string& body, const std::string& key, size_t start_pos = 0) {
    std::string needle = "\"" + key + "\"";
    size_t pos = body.find(needle, start_pos);
    if (pos == std::string::npos) return {};
    pos = body.find(':', pos + needle.size());
    if (pos == std::string::npos) return {};
    pos = body.find('"', pos + 1);
    if (pos == std::string::npos) return {};
    ++pos;
    std::string out;
    while (pos < body.size() && body[pos] != '"') {
        if (body[pos] == '\\' && pos + 1 < body.size()) {
            ++pos;
            out.push_back(body[pos]);
        } else {
            out.push_back(body[pos]);
        }
        ++pos;
    }
    return out;
}

std::string find_zip_download_url(const std::string& body) {
    size_t pos = 0;
    while (true) {
        size_t found = body.find("\"browser_download_url\"", pos);
        if (found == std::string::npos) break;
        std::string url = extract_json_string(body, "browser_download_url", found);
        if (url.size() > 4 && url.substr(url.size() - 4) == ".zip") {
            return url;
        }
        pos = found + 20;
    }
    return {};
}

std::array<int, 3> parse_semver(const std::wstring& ver) {
    std::array<int, 3> out{0, 0, 0};
    size_t idx = 0;
    if (!ver.empty() && (ver[0] == L'v' || ver[0] == L'V')) idx = 1;
    int part = 0;
    int cur = 0;
    for (; idx < ver.size() && part < 3; ++idx) {
        wchar_t c = ver[idx];
        if (c >= L'0' && c <= L'9') {
            cur = cur * 10 + (c - L'0');
        } else if (c == L'.') {
            out[static_cast<size_t>(part++)] = cur;
            cur = 0;
        } else {
            break;
        }
    }
    if (part < 3) out[static_cast<size_t>(part)] = cur;
    return out;
}
} // namespace

bool AutoUpdater::is_newer_version(const std::wstring& current, const std::wstring& latest) {
    return parse_semver(latest) > parse_semver(current);
}

UpdateInfo AutoUpdater::check_latest() {
    UpdateInfo info;
    info.current_version = kAppVersion;

    std::wstring ua = std::wstring(L"FuckWindows-Updater/") + kAppVersion;
    UniqueWinHttp session(WinHttpOpen(ua.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                      WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session) {
        info.status = L"Update check failed: WinHttpOpen error";
        return info;
    }

    WinHttpSetTimeouts(session.h, 6000, 6000, 8000, 8000);
    UniqueWinHttp connect(WinHttpConnect(session.h, L"api.github.com", INTERNET_DEFAULT_HTTPS_PORT, 0));
    if (!connect) {
        info.status = L"Update check failed: cannot reach api.github.com";
        return info;
    }

    std::wstring path = std::wstring(L"/repos/") + kRepoOwner + L"/" + kRepoName + L"/releases/latest";
    UniqueWinHttp req(WinHttpOpenRequest(connect.h, L"GET", path.c_str(), nullptr,
                                         WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
    if (!req) {
        info.status = L"Update check failed: request init error";
        return info;
    }

    const wchar_t* headers = L"Accept: application/vnd.github+json\r\n";
    if (!WinHttpSendRequest(req.h, headers, static_cast<DWORD>(wcslen(headers)),
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(req.h, nullptr)) {
        info.status = L"Update check offline or timed out";
        return info;
    }

    DWORD status_code = 0;
    DWORD sc_size = sizeof(status_code);
    WinHttpQueryHeaders(req.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status_code, &sc_size, WINHTTP_NO_HEADER_INDEX);
    if (status_code != 200) {
        info.status = L"GitHub API returned HTTP " + std::to_wstring(status_code);
        return info;
    }

    std::string body;
    DWORD avail = 0;
    while (WinHttpQueryDataAvailable(req.h, &avail) && avail > 0) {
        std::vector<char> chunk(avail);
        DWORD read = 0;
        if (!WinHttpReadData(req.h, chunk.data(), avail, &read) || read == 0) break;
        body.append(chunk.data(), read);
        if (body.size() > 512 * 1024) break;
    }

    std::string tag = extract_json_string(body, "tag_name");
    std::string zip_url = find_zip_download_url(body);
    if (tag.empty()) {
        info.status = L"No published GitHub release found yet";
        return info;
    }

    info.checked = true;
    info.latest_version = utf8_to_wide(tag);
    info.download_url = utf8_to_wide(zip_url);

    if (is_newer_version(info.current_version, info.latest_version) && !info.download_url.empty()) {
        info.available = true;
        info.status = L"Update available: " + info.latest_version + L" (current v" + info.current_version + L")";
    } else {
        info.available = false;
        info.status = L"Up to date (v" + info.current_version + L")";
    }
    return info;
}

bool AutoUpdater::download_and_launch_installer(
    const std::wstring& download_url,
    const std::function<void(float, const std::wstring&)>& on_progress,
    std::wstring& err_out) {
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256]{};
    wchar_t path[1024]{};
    uc.lpszHostName = host;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 1024;
    if (!WinHttpCrackUrl(download_url.c_str(), static_cast<DWORD>(download_url.size()), 0, &uc)) {
        err_out = L"Invalid update URL";
        return false;
    }

    std::wstring ua = std::wstring(L"FuckWindows-Updater/") + kAppVersion;
    UniqueWinHttp session(WinHttpOpen(ua.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                      WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session) { err_out = L"WinHttpOpen failed"; return false; }

    DWORD redir = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    WinHttpSetOption(session.h, WINHTTP_OPTION_REDIRECT_POLICY, &redir, sizeof(redir));
    WinHttpSetTimeouts(session.h, 8000, 8000, 15000, 30000);

    UniqueWinHttp connect(WinHttpConnect(session.h, host, uc.nPort, 0));
    if (!connect) { err_out = L"Connection failed"; return false; }

    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    UniqueWinHttp req(WinHttpOpenRequest(connect.h, L"GET", path, nullptr,
                                         WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags));
    if (!req) { err_out = L"Request creation failed"; return false; }

    if (!WinHttpSendRequest(req.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(req.h, nullptr)) {
        err_out = L"Download request failed";
        return false;
    }

    DWORD status_code = 0;
    DWORD sc_size = sizeof(status_code);
    WinHttpQueryHeaders(req.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status_code, &sc_size, WINHTTP_NO_HEADER_INDEX);
    if (status_code != 200) {
        err_out = L"Download HTTP " + std::to_wstring(status_code);
        return false;
    }

    wchar_t cl_buf[64]{};
    DWORD cl_sz = sizeof(cl_buf);
    unsigned long long total_bytes = 0;
    if (WinHttpQueryHeaders(req.h, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX,
                            cl_buf, &cl_sz, WINHTTP_NO_HEADER_INDEX)) {
        total_bytes = _wcstoui64(cl_buf, nullptr, 10);
    }

    wchar_t temp_dir[MAX_PATH]{};
    GetTempPathW(MAX_PATH, temp_dir);
    std::filesystem::path zip_path = std::filesystem::path(temp_dir) / L"FuckWindows_update.zip";
    std::ofstream out(zip_path, std::ios::binary | std::ios::trunc);
    if (!out) { err_out = L"Could not write temp zip file"; return false; }

    unsigned long long downloaded = 0;
    std::vector<char> buf(65536);
    while (true) {
        DWORD read = 0;
        if (!WinHttpReadData(req.h, buf.data(), static_cast<DWORD>(buf.size()), &read)) {
            err_out = L"Network read error during download";
            return false;
        }
        if (read == 0) break;
        out.write(buf.data(), static_cast<std::streamsize>(read));
        downloaded += read;
        if (on_progress) {
            float pct = (total_bytes > 0) ? static_cast<float>(downloaded) / static_cast<float>(total_bytes) : 0.5f;
            if (pct > 1.0f) pct = 1.0f;
            int kb = static_cast<int>(downloaded / 1024ULL);
            on_progress(pct, L"Downloading update... " + std::to_wstring(kb) + L" KB");
        }
    }
    out.close();

    // Validate zip header (PK)
    std::ifstream check(zip_path, std::ios::binary);
    char magic[2]{};
    check.read(magic, 2);
    check.close();
    if (downloaded < 1024 || magic[0] != 'P' || magic[1] != 'K') {
        err_out = L"Downloaded file is not a valid ZIP archive";
        return false;
    }

    wchar_t exe_path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
    std::filesystem::path script_path = std::filesystem::path(temp_dir) / L"fw_apply_update.ps1";

    std::wofstream ps(script_path, std::ios::trunc);
    if (!ps) { err_out = L"Could not write updater script"; return false; }
    ps << L"$pidToWait = " << GetCurrentProcessId() << L"\n";
    ps << L"$zip = '" << zip_path.wstring() << L"'\n";
    ps << L"$target = '" << exe_path << L"'\n";
    ps << L"$stage = Join-Path $env:TEMP 'FuckWindows_stage'\n";
    ps << L"try { Wait-Process -Id $pidToWait -Timeout 15 -ErrorAction SilentlyContinue } catch {}\n";
    ps << L"Start-Sleep -Milliseconds 300\n";
    ps << L"if (Test-Path $stage) { Remove-Item $stage -Recurse -Force -ErrorAction SilentlyContinue }\n";
    ps << L"Expand-Archive -Path $zip -DestinationPath $stage -Force\n";
    ps << L"$newExe = Get-ChildItem -Path $stage -Filter 'FuckWindows.exe' -Recurse | Select-Object -First 1\n";
    ps << L"if ($newExe) {\n";
    ps << L"  for ($i = 0; $i -lt 10; $i++) {\n";
    ps << L"    try { Copy-Item -Path $newExe.FullName -Destination $target -Force; break } catch { Start-Sleep -Milliseconds 250 }\n";
    ps << L"  }\n";
    ps << L"  Start-Process -FilePath $target\n";
    ps << L"}\n";
    ps << L"Remove-Item $zip -Force -ErrorAction SilentlyContinue\n";
    ps << L"Remove-Item $stage -Recurse -Force -ErrorAction SilentlyContinue\n";
    ps << L"Remove-Item $MyInvocation.MyCommand.Path -Force -ErrorAction SilentlyContinue\n";
    ps.close();

    if (on_progress) on_progress(1.0f, L"Installing update silently and relaunching...");

    std::wstring cmd = L"powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -WindowStyle Hidden -File \"" +
                       script_path.wstring() + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        err_out = L"Failed to launch silent updater helper";
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

} // namespace maxopt
