#pragma once

#include "visual.hpp"

#include "compose/layout/node.hpp"

#include <functional>
#include <string>

@class ComposeClickView;

namespace compose::appkit {

/// The element of OnClick: a view around the layers of its content.
class ClickElement : public layout::WrapperElement, public Visual {
public:
    ClickElement();
    ~ClickElement() override;

    // For VoiceOver.
    std::string label; // replaces the texts inside
    std::string title; // if the element has no text
    std::string hint;

    /// Without `enabled`, the element is pale and ignores a click.
    void set(std::function<void()> action, bool enabled);

    bool activate() override;

    NSView *view() const override;
    NSView *focus_view() const override { return view(); }
    CALayer *layer() const override;

private:
    std::function<void()> action_;
    bool enabled_ = true;
    ComposeClickView *view_;
};

} // namespace compose::appkit
