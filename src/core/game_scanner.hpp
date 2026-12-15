#pragma once

#include <string>
#include <vector>

namespace maxopt {

struct GameEntry {
    size_t index = 0;
    std::wstring name;
    std::wstring launcher;
    std::wstring exe_path;
    std::wstring exe_name;
    bool high_perf_gpu = false;
    bool high_cpu_prio = false;
};

class GameScanner {
public:
    void scan();
    std::vector<GameEntry> entries() const { return entries_; }
    bool set_high_perf_gpu(size_t index, bool enable, std::wstring& msg_out);
    bool set_high_cpu_priority(size_t index, bool enable, std::wstring& msg_out);

private:
    std::vector<GameEntry> entries_;
};

} // namespace maxopt
