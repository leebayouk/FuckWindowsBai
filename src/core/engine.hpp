#pragma once

#include "core/snapshot.hpp"
#include "core/tweak_base.hpp"
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace maxopt {

struct TweakView {
    size_t index = 0;
    std::wstring id;
    std::wstring name;
    std::wstring description;
    Category category = Category::Power;
    bool requires_reboot = false;
    TweakState state = TweakState::Default;
    std::wstring detail;
};

class OptimizerEngine {
public:
    OptimizerEngine();

    void inspect_all();
    std::vector<TweakView> snapshot_views() const;
    std::wstring last_log() const;

    TweakResult create_snapshot();
    TweakResult apply_one(size_t index);
    TweakResult revert_one(size_t index);
    TweakResult apply_all();
    TweakResult revert_all();

private:
    void set_log(const std::wstring& msg);

    mutable std::mutex mtx_;
    SnapshotManager snap_;
    std::vector<std::unique_ptr<ITweak>> tweaks_;
    std::vector<TweakView> views_;
    std::wstring last_log_ = L"Vanguard-Safe profile ready. Click Snapshot or Apply All.";
};

} // namespace maxopt
