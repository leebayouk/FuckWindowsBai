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
    std::wstring install_dir;
    bool high_perf_gpu = false;
    bool high_cpu_prio = false;
    bool disable_fso = false;
    bool defender_excluded = false;
};

class GameScanner {
public:
    void scan();
    std::vector<GameEntry> entries() const { return entries_; }
    size_t count() const { return entries_.size(); }
    bool add_custom_game(const std::wstring& exe_path, std::wstring& msg_out);
    bool set_high_perf_gpu(size_t index, bool enable, std::wstring& msg_out);
    bool set_high_cpu_priority(size_t index, bool enable, std::wstring& msg_out);
    bool set_disable_fso(size_t index, bool enable, std::wstring& msg_out);
    bool set_defender_exclusion(size_t index, bool enable, std::wstring& msg_out);
    bool boost_and_launch(size_t index, std::wstring& msg_out);

private:
    std::vector<GameEntry> entries_;
};

} // namespace maxopt
