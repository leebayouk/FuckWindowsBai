#include "core/action_log.hpp"
#include "core/win_raii.hpp"

#include <shlobj.h>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace maxopt {

namespace {
constexpr unsigned long long kMaxLogBytes = 1024ULL * 1024ULL; // 1 MB rotation cap

std::wstring current_timestamp() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t buf[32]{};
    swprintf_s(buf, L"[%02u:%02u:%02u] ", st.wHour, st.wMinute, st.wSecond);
    return buf;
}
} // namespace

ActionLog::ActionLog() {
    wchar_t* prog_data = nullptr;
    std::filesystem::path dir;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_ProgramData, 0, nullptr, &prog_data)) && prog_data) {
        dir = std::filesystem::path(prog_data) / L"FuckWindowsBai" / L"logs";
        CoTaskMemFree(prog_data);
    } else {
        dir = std::filesystem::current_path() / L"logs";
    }
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    auto log_file = dir / L"session.log";
    if (std::filesystem::exists(log_file, ec) && std::filesystem::file_size(log_file, ec) > kMaxLogBytes && !ec) {
        auto old_file = dir / L"session.log.old";
        std::filesystem::remove(old_file, ec);
        std::filesystem::rename(log_file, old_file, ec);
    }
    log_path_ = log_file.wstring();
}

void ActionLog::append(const std::wstring& msg) {
    std::wstring entry = current_timestamp() + msg;
    std::lock_guard lock(mtx_);
    lines_.push_back(entry);
    if (lines_.size() > 300) {
        lines_.erase(lines_.begin());
    }
    std::ofstream f(std::filesystem::path(log_path_), std::ios::binary | std::ios::app);
    if (f) {
        f << str::wide_to_utf8(entry) << "\n";
    }
}

std::vector<std::wstring> ActionLog::lines() const {
    std::lock_guard lock(mtx_);
    return lines_;
}

} // namespace maxopt
