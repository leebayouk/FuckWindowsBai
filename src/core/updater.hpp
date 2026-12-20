#pragma once

#include <functional>
#include <string>

namespace maxopt {

struct UpdateInfo {
    bool checked = false;
    bool available = false;
    std::wstring current_version;
    std::wstring latest_version;
    std::wstring download_url;
    std::wstring sha256_url;
    std::wstring status;
};

class AutoUpdater {
public:
    static UpdateInfo check_latest();
    static bool download_and_launch_installer(
        const std::wstring& download_url,
        const std::function<void(float, const std::wstring&)>& on_progress,
        std::wstring& err_out,
        const std::wstring& sha256_url = L"");

private:
    static bool is_newer_version(const std::wstring& current, const std::wstring& latest);
};

} // namespace maxopt
