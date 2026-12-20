#include "core/updater.hpp"
#include "core/pure_logic.hpp"
#include "core/version.hpp"
#include "core/win_raii.hpp"

#include <winhttp.h>
#include <bcrypt.h>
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
    if (sz <= 0) return {};
    std::wstring out(static_cast<size_t>(sz), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), sz);
    return out;
}

std::string wide_to_utf8(const std::wstring& w) {
    if (w.empty()) return {};
    int sz = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (sz <= 0) return {};
    std::string out(static_cast<size_t>(sz), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), sz, nullptr, nullptr);
    return out;
}

bool check_latest_via_web_redirect(const std::wstring& ua, std::wstring& tag_out, std::wstring& url_out, std::wstring& sha_url_out) {
    UniqueWinHttp session(WinHttpOpen(ua.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                      WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session) return false;
    DWORD no_redir = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    WinHttpSetOption(session.h, WINHTTP_OPTION_REDIRECT_POLICY, &no_redir, sizeof(no_redir));
    WinHttpSetTimeouts(session.h, 6000, 6000, 8000, 8000);

    UniqueWinHttp connect(WinHttpConnect(session.h, L"github.com", INTERNET_DEFAULT_HTTPS_PORT, 0));
    if (!connect) return false;

    std::wstring path = std::wstring(L"/") + kRepoOwner + L"/" + kRepoName + L"/releases/latest";
    UniqueWinHttp req(WinHttpOpenRequest(connect.h, L"HEAD", path.c_str(), nullptr,
                                         WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
    if (!req) return false;
    const wchar_t* fb_hdr = L"Cache-Control: no-cache\r\nPragma: no-cache\r\n";
    if (!WinHttpSendRequest(req.h, fb_hdr, static_cast<DWORD>(wcslen(fb_hdr)), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(req.h, nullptr)) {
        return false;
    }

    DWORD status_code = 0;
    DWORD sc_size = sizeof(status_code);
    WinHttpQueryHeaders(req.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status_code, &sc_size, WINHTTP_NO_HEADER_INDEX);
    if (status_code < 300 || status_code >= 400) return false;

    wchar_t loc[1024]{};
    DWORD loc_sz = sizeof(loc);
    if (!WinHttpQueryHeaders(req.h, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                             loc, &loc_sz, WINHTTP_NO_HEADER_INDEX)) {
        return false;
    }

    std::wstring tag = logic::extract_tag_from_redirect_location(loc);
    if (tag.empty()) return false;
    tag_out = tag;
    url_out = std::wstring(L"https://github.com/") + kRepoOwner + L"/" + kRepoName +
              L"/releases/download/" + tag + L"/" + kRepoName + L"-" + tag + L"-win64.zip";
    sha_url_out = std::wstring(L"https://github.com/") + kRepoOwner + L"/" + kRepoName +
                  L"/releases/download/" + tag + L"/SHA256SUMS.txt";
    return true;
}
bool compute_file_sha256_hex(const std::filesystem::path& file_path, std::string& hex_out) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0) return false;
    struct AlgGuard { BCRYPT_ALG_HANDLE h; ~AlgGuard() { if (h) BCryptCloseAlgorithmProvider(h, 0); } } ag{alg};

    DWORD hash_len = 0, cb_res = 0;
    if (BCryptGetProperty(alg, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&hash_len), sizeof(hash_len), &cb_res, 0) < 0 ||
        hash_len != 32) {
        return false;
    }

    BCRYPT_HASH_HANDLE hhash = nullptr;
    if (BCryptCreateHash(alg, &hhash, nullptr, 0, nullptr, 0, 0) < 0) return false;
    struct HashGuard { BCRYPT_HASH_HANDLE h; ~HashGuard() { if (h) BCryptDestroyHash(h); } } hg{hhash};

    std::ifstream in(file_path, std::ios::binary);
    if (!in) return false;
    std::vector<BYTE> buf(65536);
    while (in) {
        in.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
        std::streamsize got = in.gcount();
        if (got > 0) {
            if (BCryptHashData(hhash, buf.data(), static_cast<ULONG>(got), 0) < 0) return false;
        }
    }

    std::vector<uint8_t> digest(hash_len);
    if (BCryptFinishHash(hhash, digest.data(), hash_len, 0) < 0) return false;
    hex_out = logic::bytes_to_hex(digest);
    return hex_out.size() == 64;
}

bool fetch_https_small_text(const std::wstring& url, const std::wstring& ua, std::string& body_out) {
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256]{};
    wchar_t path[1024]{};
    uc.lpszHostName = host;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 1024;
    if (!WinHttpCrackUrl(url.c_str(), static_cast<DWORD>(url.size()), 0, &uc) ||
        uc.nScheme != INTERNET_SCHEME_HTTPS) {
        return false;
    }
    UniqueWinHttp session(WinHttpOpen(ua.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                      WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session) return false;
    DWORD redir = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    WinHttpSetOption(session.h, WINHTTP_OPTION_REDIRECT_POLICY, &redir, sizeof(redir));
    WinHttpSetTimeouts(session.h, 6000, 6000, 8000, 10000);

    UniqueWinHttp connect(WinHttpConnect(session.h, host, uc.nPort, 0));
    if (!connect) return false;
    UniqueWinHttp req(WinHttpOpenRequest(connect.h, L"GET", path, nullptr,
                                         WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
    if (!req) return false;
    if (!WinHttpSendRequest(req.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(req.h, nullptr)) {
        return false;
    }
    DWORD status_code = 0;
    DWORD sc_size = sizeof(status_code);
    WinHttpQueryHeaders(req.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status_code, &sc_size, WINHTTP_NO_HEADER_INDEX);
    if (status_code != 200) return false;

    body_out.clear();
    DWORD avail = 0;
    while (WinHttpQueryDataAvailable(req.h, &avail) && avail > 0) {
        std::vector<char> chunk(avail);
        DWORD read = 0;
        if (!WinHttpReadData(req.h, chunk.data(), avail, &read) || read == 0) break;
        body_out.append(chunk.data(), read);
        if (body_out.size() > 64 * 1024) break;
    }
    return !body_out.empty();
}
} // namespace

bool AutoUpdater::is_newer_version(const std::wstring& current, const std::wstring& latest) {
    return logic::is_newer_version(current, latest);
}

UpdateInfo AutoUpdater::check_latest() {
    UpdateInfo info;
    info.current_version = kAppVersion;

    std::wstring ua = std::wstring(L"FuckWindowsBai-Updater/") + kAppVersion;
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

    const wchar_t* headers = L"Accept: application/vnd.github+json\r\nCache-Control: no-cache\r\nPragma: no-cache\r\n";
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
        std::wstring fb_tag, fb_url, fb_sha;
        if (check_latest_via_web_redirect(ua, fb_tag, fb_url, fb_sha)) {
            info.checked = true;
            info.latest_version = fb_tag;
            info.download_url = fb_url;
            info.sha256_url = fb_sha;
            if (is_newer_version(info.current_version, info.latest_version)) {
                info.available = true;
                info.status = L"Update available: " + info.latest_version + L" (current v" + info.current_version + L")";
            } else {
                info.available = false;
                info.status = L"Up to date (v" + info.current_version + L")";
            }
            return info;
        }
        if (status_code == 403 || status_code == 429) {
            info.status = L"Update check failed: GitHub API rate limit (HTTP " + std::to_wstring(status_code) + L")";
        } else {
            info.status = L"Update check failed: GitHub API returned HTTP " + std::to_wstring(status_code);
        }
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

    std::string tag = logic::extract_json_string(body, "tag_name");
    std::string zip_url = logic::find_zip_download_url(body);
    std::string sha_url = logic::find_sha256sums_download_url(body);
    if (tag.empty()) {
        info.status = L"No published GitHub release found yet";
        return info;
    }

    info.checked = true;
    info.latest_version = utf8_to_wide(tag);
    info.download_url = utf8_to_wide(zip_url);
    info.sha256_url = utf8_to_wide(sha_url);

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
    std::wstring& err_out,
    const std::wstring& sha256_url) {
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256]{};
    wchar_t path[1024]{};
    uc.lpszHostName = host;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 1024;
    if (!WinHttpCrackUrl(download_url.c_str(), static_cast<DWORD>(download_url.size()), 0, &uc) ||
        uc.nScheme != INTERNET_SCHEME_HTTPS) {
        err_out = L"Invalid or non-HTTPS update URL";
        return false;
    }

    std::wstring ua = std::wstring(L"FuckWindowsBai-Updater/") + kAppVersion;
    UniqueWinHttp session(WinHttpOpen(ua.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                      WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session) { err_out = L"WinHttpOpen failed"; return false; }

    DWORD redir = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    WinHttpSetOption(session.h, WINHTTP_OPTION_REDIRECT_POLICY, &redir, sizeof(redir));
    WinHttpSetTimeouts(session.h, 8000, 8000, 15000, 30000);

    UniqueWinHttp connect(WinHttpConnect(session.h, host, uc.nPort, 0));
    if (!connect) { err_out = L"Connection failed"; return false; }

    UniqueWinHttp req(WinHttpOpenRequest(connect.h, L"GET", path, nullptr,
                                         WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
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
    std::filesystem::path zip_path = std::filesystem::path(temp_dir) / L"FuckWindowsBai_update.zip";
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
        if (!out.good()) {
            err_out = L"Disk write error during download";
            return false;
        }
        downloaded += read;
        if (on_progress) {
            float pct = (total_bytes > 0) ? (static_cast<float>(downloaded) / static_cast<float>(total_bytes)) * 0.92f : 0.5f;
            if (pct > 0.92f) pct = 0.92f;
            int kb = static_cast<int>(downloaded / 1024ULL);
            if (total_bytes > 0) {
                int tot_kb = std::max(1, static_cast<int>(total_bytes / 1024ULL));
                int disp_pct = std::min(99, static_cast<int>((downloaded * 100ULL) / total_bytes));
                on_progress(pct, L"Downloading update... " + std::to_wstring(disp_pct) + L"% (" +
                                 std::to_wstring(kb) + L" / " + std::to_wstring(tot_kb) + L" KB)");
            } else {
                on_progress(pct, L"Downloading update... " + std::to_wstring(kb) + L" KB");
            }
        }
    }
    out.close();

    std::ifstream check(zip_path, std::ios::binary);
    char magic[2]{};
    check.read(magic, 2);
    check.close();
    if (downloaded < 1024 || magic[0] != 'P' || magic[1] != 'K') {
        std::error_code ec;
        std::filesystem::remove(zip_path, ec);
        err_out = L"Downloaded file is not a valid ZIP archive";
        return false;
    }

    if (!sha256_url.empty()) {
        if (on_progress) on_progress(0.94f, L"Verifying SHA-256 package checksum...");
        std::string sums_body;
        if (fetch_https_small_text(sha256_url, ua, sums_body)) {
            std::string asset_name = wide_to_utf8(download_url);
            size_t slash = asset_name.find_last_of('/');
            if (slash != std::string::npos) asset_name = asset_name.substr(slash + 1);
            std::string expected = logic::parse_expected_sha256_for_asset(sums_body, asset_name);
            if (!expected.empty()) {
                std::string actual;
                if (!compute_file_sha256_hex(zip_path, actual) || actual != expected) {
                    std::error_code ec;
                    std::filesystem::remove(zip_path, ec);
                    err_out = L"SHA-256 checksum mismatch (update download corrupted or tampered)";
                    return false;
                }
            }
        }
    }

    wchar_t exe_path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
    std::filesystem::path script_path = std::filesystem::path(temp_dir) / L"fw_apply_update.ps1";

    std::wstring ps_body;
    ps_body += L"$ErrorActionPreference = 'Stop'\r\n";
    ps_body += L"$pidToWait = " + std::to_wstring(GetCurrentProcessId()) + L"\r\n";
    ps_body += L"$zip = '" + logic::ps_escape_single_quoted(zip_path.wstring()) + L"'\r\n";
    ps_body += L"$target = '" + logic::ps_escape_single_quoted(exe_path) + L"'\r\n";
    ps_body += L"$backup = $target + '.old'\r\n";
    ps_body += L"$stage = Join-Path $env:TEMP 'FuckWindowsBai_stage'\r\n";
    ps_body += L"$logDir = Join-Path $env:ProgramData 'FuckWindowsBai\\logs'\r\n";
    ps_body += L"$logFile = Join-Path $logDir 'updater.log'\r\n";
    ps_body += L"try { Wait-Process -Id $pidToWait -Timeout 20 -ErrorAction SilentlyContinue } catch {}\r\n";
    ps_body += L"Start-Sleep -Milliseconds 400\r\n";
    ps_body += L"if (Test-Path $stage) { Remove-Item $stage -Recurse -Force -ErrorAction SilentlyContinue }\r\n";
    ps_body += L"Expand-Archive -Path $zip -DestinationPath $stage -Force\r\n";
    ps_body += L"$newExe = Get-ChildItem -Path $stage -Filter 'FuckWindowsBai.exe' -Recurse | Select-Object -First 1\r\n";
    ps_body += L"if ($newExe) {\r\n";
    ps_body += L"  $replaced = $false\r\n";
    ps_body += L"  $lastErr = ''\r\n";
    ps_body += L"  for ($i = 0; $i -lt 20; $i++) {\r\n";
    ps_body += L"    try {\r\n";
    ps_body += L"      if (Test-Path $backup) { Remove-Item $backup -Force -ErrorAction SilentlyContinue }\r\n";
    ps_body += L"      if (Test-Path $target) { Move-Item -Path $target -Destination $backup -Force -ErrorAction Stop }\r\n";
    ps_body += L"      Copy-Item -Path $newExe.FullName -Destination $target -Force -ErrorAction Stop\r\n";
    ps_body += L"      $replaced = $true\r\n";
    ps_body += L"      break\r\n";
    ps_body += L"    } catch {\r\n";
    ps_body += L"      $lastErr = $_.Exception.Message\r\n";
    ps_body += L"      Start-Sleep -Milliseconds 300\r\n";
    ps_body += L"    }\r\n";
    ps_body += L"  }\r\n";
    ps_body += L"  if (-not $replaced) {\r\n";
    ps_body += L"    if (-not (Test-Path $target) -and (Test-Path $backup)) {\r\n";
    ps_body += L"      try { Move-Item -Path $backup -Destination $target -Force -ErrorAction Stop } catch {}\r\n";
    ps_body += L"    }\r\n";
    ps_body += L"    try {\r\n";
    ps_body += L"      New-Item -ItemType Directory -Force -Path $logDir | Out-Null\r\n";
    ps_body += L"      Add-Content -Path $logFile -Value \"$(Get-Date -Format o) Update replace failed: $lastErr\"\r\n";
    ps_body += L"    } catch {}\r\n";
    ps_body += L"  } else {\r\n";
    ps_body += L"    Remove-Item $backup -Force -ErrorAction SilentlyContinue\r\n";
    ps_body += L"  }\r\n";
    ps_body += L"  if (Test-Path $target) { Start-Process -FilePath $target }\r\n";
    ps_body += L"}\r\n";
    ps_body += L"Remove-Item $zip -Force -ErrorAction SilentlyContinue\r\n";
    ps_body += L"Remove-Item $stage -Recurse -Force -ErrorAction SilentlyContinue\r\n";
    ps_body += L"Remove-Item $MyInvocation.MyCommand.Path -Force -ErrorAction SilentlyContinue\r\n";

    std::ofstream ps(script_path, std::ios::binary | std::ios::trunc);
    if (!ps) { err_out = L"Could not write updater script"; return false; }
    const unsigned char bom[3] = {0xEF, 0xBB, 0xBF};
    ps.write(reinterpret_cast<const char*>(bom), 3);
    std::string utf8_script = wide_to_utf8(ps_body);
    ps.write(utf8_script.data(), static_cast<std::streamsize>(utf8_script.size()));
    ps.close();

    if (on_progress) on_progress(0.96f, L"Extracting update package...");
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
