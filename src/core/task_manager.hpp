#pragma once

#include <string>
#include <vector>

namespace maxopt {

struct ScheduledTaskItem {
    size_t index = 0;
    std::wstring folder;
    std::wstring name;
    bool enabled = true;
};

class ScheduledTaskManager {
public:
    void scan();
    std::vector<ScheduledTaskItem> items() const { return items_; }
    bool set_enabled(size_t index, bool enable, std::wstring& msg_out);

    static bool is_auto_reapply_task_enabled();
    static bool set_auto_reapply_task(bool enable, const std::wstring& exe_path, std::wstring& msg_out);

private:
    std::vector<ScheduledTaskItem> items_;
};

} // namespace maxopt
