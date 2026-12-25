#include "composi/ui/style.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/build_context.hpp"
#include "composi/composition/component.hpp"

#include <initializer_list>
#include <memory>
#include <utility>
#include <variant>

namespace composi::ui {
namespace {

NodeBuilder rectangle(PaintStyle style) {
    return [style] {
        Fill(Rectangle{}, style);
    };
}

} // namespace

Color::operator NodeBuilder() const {
    return rectangle(*this);
}
Material::operator NodeBuilder() const {
    return rectangle(*this);
}

template <class T>
StyleKey<T>::operator NodeBuilder() const {
    return rectangle(*this);
}
template class StyleKey<Color>;
template class StyleKey<Paint>;

Color ColorStyle::current() const {
    auto const *key = std::get_if<ColorKey const *>(&value_);
    return key != nullptr ? (*key)->current() : std::get<Color>(value_);
}

Paint PaintStyle::current() const {
    if (auto const *color = std::get_if<ColorKey const *>(&value_)) {
        return (*color)->current();
    }
    if (auto const *paint = std::get_if<PaintKey const *>(&value_)) {
        return (*paint)->current();
    }
    if (auto const *material = std::get_if<Material>(&value_)) {
        return *material;
    }
    return std::get<Color>(value_);
}

Theme::Theme(std::initializer_list<Entry> entries) {
    for (Entry const &entry : entries) {
        values_.push_back(entry.value);
    }
}

void ProvideTheme(Theme const &theme,
                  NodeBuilder content) {
    auto node = std::make_shared<ComponentNode>(content.body(), content.identity());
    node->locals = theme.values();
    BuildContext::emit(std::move(node));
}

} // namespace composi::ui
