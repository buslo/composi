#pragma once

#include "composi/layout/element.hpp"
#include "composi/ui/platform/system_tray.hpp"

#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>

#include <functional>
#include <memory>
#include <string>

@class ComposiTrayTarget;

namespace composi::ui {

/// A place of AppKit as a TrayAnchor has it: y goes down, from the top left corner of the main screen.
layout::Rect from_top_left(NSRect rect);

/// The element of tray_icon(). It has no place in a window.
class TrayIconElement : public layout::Element {
public:
    explicit TrayIconElement(std::shared_ptr<TrayAnchor> const &anchor);
    ~TrayIconElement() override;

    void set(SystemTrayOptions const &options,
             std::function<void(bool)> click,
             bool is_open);

    /// Handles a click on the icon.
    void clicked(bool is_secondary) const;

    NSStatusItem *item() const {
        return item_;
    }

protected:
    layout::Size pick_size(layout::Proposal) override {
        return {};
    }

private:
    void show_highlight(bool on);

    NSStatusItem *item_;
    ComposiTrayTarget *target_;
    id clicks_;
    std::shared_ptr<TrayAnchor> anchor_;
    std::string file_;
    std::function<void(bool)> click_;
    CALayer *highlight_ = [CALayer layer];
};

} // namespace composi::ui
