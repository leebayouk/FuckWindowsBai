#pragma once
#include "core/tweak_base.hpp"
#include <vector>

namespace maxopt {

class ServiceDebloatTweak : public ITweak {
public:
    ServiceDebloatTweak(std::wstring id, std::wstring name, std::wstring desc,
                        std::wstring what, std::wstring on_enable, std::wstring on_disable,
                        std::wstring safety, std::vector<std::wstring> services, bool optional = false);

    std::wstring id() const override { return id_; }
    std::wstring name() const override { return name_; }
    std::wstring description() const override { return desc_; }
    std::wstring what_it_does() const override { return what_; }
    std::wstring on_enable_info() const override { return on_enable_; }
    std::wstring on_disable_info() const override { return on_disable_; }
    std::wstring safety_note() const override { return safety_; }
    Category category() const override { return Category::ServicesTasks; }
    bool is_optional() const override { return optional_; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;

    static bool is_protected_service(const std::wstring& svc);

private:
    std::wstring id_;
    std::wstring name_;
    std::wstring desc_;
    std::wstring what_;
    std::wstring on_enable_;
    std::wstring on_disable_;
    std::wstring safety_;
    std::vector<std::wstring> services_;
    bool optional_ = false;
};

} // namespace maxopt
