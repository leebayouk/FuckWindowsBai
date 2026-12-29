#include "tweaks/cleanup_tweak.hpp"

#include <windows.h>
#include <shlobj.h>
#include <chrono>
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
        dirs.emplace_back(base / L"NVIDIA" / L"DXCache");
        dirs.emplace_back(base / L"NVIDIA" / L"GLCache");
        dirs.emplace_back(base / L"NVIDIA Corporation" / L"NV_Cache");
        dirs.emplace_back(base / L"AMD" / L"DxCache");
        dirs.emplace_back(base / L"AMD" / L"GLCache");
        dirs.emplace_back(base / L"TslGame" / L"Saved" / L"Crashes");
        dirs.emplace_back(base / L"TslGame" / L"Saved" / L"Logs");
        dirs.emplace_back(base / L"FortniteGame" / L"Saved" / L"Crashes");
        dirs.emplace_back(base / L"VALORANT" / L"Saved" / L"Crashes");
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
        std::error_code f_ec;
        if (it->is_symlink(f_ec) || it.depth() >= 4) { it.disable_recursion_pending(); if (it->is_symlink(f_ec)) continue; }
        if (it->is_regular_file(f_ec) && !f_ec) {
            auto sz = it->file_size(f_ec);
            if (!f_ec) total += sz;
        }
    }
    return total;
}
} // namespace

TweakState TempCacheCleanupTweak::inspect(std::wstring& detail_out) {
    unsigned long long bytes = 0;
    for (const auto& d : cleanup_targets()) bytes += measure_dir_bytes(d);
    unsigned long long mb = bytes / (1024ULL * 1024ULL);
    detail_out = std::to_wstring(mb) + L" MB in Temp, NVIDIA/AMD/D3D Shader Caches & Crash Dumps";
    return (mb < 25) ? TweakState::Applied : TweakState::Default;
}

TweakResult TempCacheCleanupTweak::apply(SnapshotManager&) {
    auto targets = cleanup_targets();
    unsigned long long before = 0;
    for (const auto& d : targets) before += measure_dir_bytes(d);

    size_t deleted = 0;
    const auto now_ft = std::filesystem::file_time_type::clock::now();
    for (size_t di = 0; di < targets.size(); ++di) {
        const auto& dir = targets[di];
        const bool is_temp_dir = (di < 2); // User %TEMP% and Windows\Temp
        std::error_code ec;
        if (!std::filesystem::exists(dir, ec)) continue;
        for (auto it = std::filesystem::directory_iterator(
                 dir, std::filesystem::directory_options::skip_permission_denied, ec);
             it != std::filesystem::directory_iterator(); it.increment(ec)) {
            if (ec) { ec.clear(); continue; }
            std::error_code sym_ec;
            if (it->is_symlink(sym_ec)) continue;
            if (is_temp_dir) {
                std::error_code tm_ec;
                auto lwt = it->last_write_time(tm_ec);
                if (!tm_ec && (now_ft - lwt) < std::chrono::minutes(60)) continue;
            }
            std::error_code rm_ec;
            auto count = std::filesystem::remove_all(it->path(), rm_ec);
            if (count > 0 && count != static_cast<std::uintmax_t>(-1)) {
                deleted += static_cast<size_t>(count);
            }
        }
    }

    unsigned long long after = 0;
    for (const auto& d : targets) after += measure_dir_bytes(d);
    unsigned long long freed_mb = (before > after) ? ((before - after) / (1024ULL * 1024ULL)) : 0;
    return {true, false, L"Cleared " + std::to_wstring(deleted) + L" item(s), freed ~" + std::to_wstring(freed_mb) + L" MB"};
}

TweakResult TempCacheCleanupTweak::revert(SnapshotManager&) {
    return {true, false, L"Temp files and DirectX shaders regenerate automatically as needed"};
}

} // namespace maxopt
