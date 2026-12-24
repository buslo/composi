#pragma once

#include "visual.hpp"

#include "compose/layout/node.hpp"

#include <functional>

@class ComposeClickView;

namespace compose::appkit {

/// The element of OnClick: a view around the layers of its content.
class ClickElement : public layout::WrapperElement, public Visual {
public:
    ClickElement();
    ~ClickElement() override;

    std::function<void()> action;

    NSView *view() const override;
    CALayer *layer() const override;

private:
    ComposeClickView *view_;
};

} // namespace compose::appkit
