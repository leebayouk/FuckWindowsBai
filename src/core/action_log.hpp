#pragma once

#include <mutex>
#include <string>
#include <vector>

namespace maxopt {

class ActionLog {
public:
    ActionLog();
    void append(const std::wstring& msg);
    std::vector<std::wstring> lines() const;
    std::wstring log_file_path() const { return log_path_; }

private:
    mutable std::mutex mtx_;
    std::vector<std::wstring> lines_;
    std::wstring log_path_;
};

} // namespace maxopt
