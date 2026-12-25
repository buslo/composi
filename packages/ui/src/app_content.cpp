#include "composi/ui/platform/app_content.hpp"

#include "composi/ui/platform/platform.hpp"
#include "composi/ui/system_appearance.hpp"

#include "composi/composition/component.hpp"

#include <utility>

namespace composi::ui {

SystemValues::SystemValues()
    : appearance_(read_system_appearance()) {}

NodeBuilder SystemValues::around(NodeBuilder content) const {
    return [appearance = appearance_, content = std::move(content)] {
        ProvideLocal(
           system_appearance,
           *appearance,
           content);
    };
}

void SystemValues::refresh() const {
    if (Appearance const now = read_system_appearance(); now != appearance_.peek()) {
        appearance_ = now;
    }
}

} // namespace composi::ui
