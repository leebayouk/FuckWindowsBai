#include "core/action_log.hpp"

#include <windows.h>
#include <shlobj.h>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace maxopt {

namespace {
std::string to_utf8(const std::wstring& w) {
    if (w.empty()) return {};
    int sz = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (sz <= 0) return {};
    std::string out(static_cast<size_t>(sz), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), sz, nullptr, nullptr);
    return out;
}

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
    log_path_ = (dir / L"session.log").wstring();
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
        f << to_utf8(entry) << "\n";
    }
}

std::vector<std::wstring> ActionLog::lines() const {
    std::lock_guard lock(mtx_);
    return lines_;
}

} // namespace maxopt
