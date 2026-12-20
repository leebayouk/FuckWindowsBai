#pragma once

#include <string>
#include <vector>

namespace maxopt {

struct AppxItem {
    size_t index = 0;
    std::wstring name;
    std::wstring full_name;
    bool is_protected = false;
};

class AppxBrowser {
public:
    void scan();
    std::vector<AppxItem> items() const { return items_; }
    size_t count() const { return items_.size(); }
    bool remove_item(size_t index, std::wstring& msg_out);

private:
    std::vector<AppxItem> items_;
};

} // namespace maxopt
