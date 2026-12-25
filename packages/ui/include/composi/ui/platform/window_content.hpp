#pragma once

#include "composi/composition/component.hpp"
#include "composi/ui/window_metrics.hpp"

#include <memory>

namespace composi::ui {

/// The content of a Window as one component, which gets the metrics of its window. A platform package calls it for its Window.
inline NodeList window_content(NodeBuilder const &content, WindowMetrics const &metrics) {
    if (!content) {
        return {};
    }
    auto node = std::make_shared<ComponentNode>(content.body(), content.identity());
    node->locals = {window_metrics.with(metrics)};
    return {std::move(node)};
}

} // namespace composi::ui
