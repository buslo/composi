#pragma once

#include "visual.hpp"

#include "composi/layout/node.hpp"

#include <functional>
#include <string>

namespace composi::ui {

/// The element of OnClick.
class ClickElement : public layout::WrapperElement, public ContainerPart {
public:
    // For a screen reader.
    std::string label; // replaces the texts inside
    std::string title; // if the element has no text
    std::string hint;

    /// Without `enabled`, the element ignores a click. It is pale then and during a press, but with `report` the content draws that.
    /// `report` gets true when a press starts, and false when it ends or leaves the element.
    void set(std::function<void()> action,
             bool enabled,
             std::function<void(bool)> report = {});
    bool is_enabled() const {
        return enabled_;
    }

    Hits hits() const override {
        return Hits::All;
    }
    bool takes_press() const override {
        return true;
    }
    bool press(Pointer const &pointer) override;
    void drag(Pointer const &pointer) override;
    void release(Pointer const &pointer) override;
    void cancel_press() override;

    /// Tab gives the focus, and a click does not, so that a text input keeps it.
    bool accepts_focus() const override {
        return enabled_;
    }
    bool takes_focus_from_click() const override {
        return false;
    }
    bool shows_focus_ring() const override {
        return true;
    }
    bool key(KeyPress const &press) override;
    bool activate() override;

private:
    void show_pressed(bool pressed);
    void fade() const;

    std::function<void()> action_;
    std::function<void(bool)> report_;
    bool enabled_ = true;
    bool pressed_ = false;
};

} // namespace composi::ui
