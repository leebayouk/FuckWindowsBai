#include "tweaks/cleanup_tweak.hpp"

#include <windows.h>
#include <shlobj.h>
#include <filesystem>
#include <vector>

namespace maxopt {

namespace {
std::vector<std::filesystem::path> cleanup_targets() {
    std::vector<std::filesystem::path> dirs;
    wchar_t tmp[MAX_PATH]{};
    if (GetTempPathW(MAX_PATH, tmp) > 0) dirs.emplace_back(tmp);

    wchar_t win[MAX_PATH]{};
    if (GetWindowsDirectoryW(win, MAX_PATH) > 0) {
        dirs.emplace_back(std::filesystem::path(win) / L"Temp");
    }

    wchar_t* local_app = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local_app)) && local_app) {
        std::filesystem::path base(local_app);
        CoTaskMemFree(local_app);
        dirs.emplace_back(base / L"D3DSCache");
        dirs.emplace_back(base / L"CrashDumps");
    }
    return dirs;
}

unsigned long long measure_dir_bytes(const std::filesystem::path& dir) {
    unsigned long long total = 0;
    std::error_code ec;
    if (!std::filesystem::exists(dir, ec)) return 0;
    for (auto it = std::filesystem::recursive_directory_iterator(
             dir, std::filesystem::directory_options::skip_permission_denied, ec);
         it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) { ec.clear(); continue; }
        if (it->is_regular_file(ec)) {
            auto sz = it->file_size(ec);
            if (!ec) total += sz;
        }
    }
    return total;
}
} // namespace

TweakState TempCacheCleanupTweak::inspect(std::wstring& detail_out) {
    unsigned long long bytes = 0;
    for (const auto& d : cleanup_targets()) bytes += measure_dir_bytes(d);
    unsigned long long mb = bytes / (1024ULL * 1024ULL);
    detail_out = std::to_wstring(mb) + L" MB in Temp, D3D Shader Cache & Crash Dumps";
    return (mb < 25) ? TweakState::Applied : TweakState::Default;
}

TweakResult TempCacheCleanupTweak::apply(SnapshotManager&) {
    unsigned long long freed_bytes = 0;
    size_t deleted = 0;
    std::error_code ec;

    for (const auto& dir : cleanup_targets()) {
        if (!std::filesystem::exists(dir, ec)) continue;
        for (auto it = std::filesystem::directory_iterator(
                 dir, std::filesystem::directory_options::skip_permission_denied, ec);
             it != std::filesystem::directory_iterator(); it.increment(ec)) {
            if (ec) { ec.clear(); continue; }
            auto p = it->path();
            unsigned long long sz = 0;
            if (it->is_regular_file(ec)) sz = it->file_size(ec);
            else if (it->is_directory(ec)) sz = measure_dir_bytes(p);

            std::error_code rm_ec;
            std::filesystem::remove_all(p, rm_ec);
            if (!rm_ec) {
                freed_bytes += sz;
                ++deleted;
            }
        }
    }

    unsigned long long mb = freed_bytes / (1024ULL * 1024ULL);
    return {true, false, L"Cleared " + std::to_wstring(deleted) + L" item(s), freed ~" + std::to_wstring(mb) + L" MB"};
}

TweakResult TempCacheCleanupTweak::revert(SnapshotManager&) {
    return {true, false, L"Temp files and DirectX shaders regenerate automatically as needed"};
}

} // namespace maxopt
