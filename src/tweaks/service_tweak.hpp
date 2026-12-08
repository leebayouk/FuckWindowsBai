#pragma once
#include "core/tweak_base.hpp"
#include <vector>

namespace maxopt {

class ServiceDebloatTweak : public ITweak {
public:
    ServiceDebloatTweak(std::wstring id, std::wstring name, std::wstring desc, std::vector<std::wstring> services);

    std::wstring id() const override { return id_; }
    std::wstring name() const override { return name_; }
    std::wstring description() const override { return desc_; }
    Category category() const override { return Category::Services; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;

    static bool is_protected_service(const std::wstring& svc);

private:
    std::wstring id_;
    std::wstring name_;
    std::wstring desc_;
    std::vector<std::wstring> services_;
};

} // namespace maxopt
