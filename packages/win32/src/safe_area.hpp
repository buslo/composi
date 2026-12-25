#pragma once

#include "visual.hpp"

#include "composi/layout/node.hpp"
#include "composi/ui/widgets.hpp"

#include <optional>

namespace composi::ui {

/// The space at the top and at the bottom of a Scroll that its content can scroll behind.
struct Insets {
    double top = 0;
    double bottom = 0;
    bool operator==(Insets const &) const = default;
};

/// The part that a Scroll and a SafeAreaInset around it share. The outer element sets `insets` before it measures the inner one.
class SafeArea {
public:
    virtual ~SafeArea() = default;
    Insets insets;
    virtual Visual const &scroll() const = 0;
    virtual bool accepts_insets() const {
        return true;
    }
};

/// The element of SafeAreaInset. The first child is the Scroll or another SafeAreaInset. The second one is the bar, if there is one.
class SafeAreaInsetElement : public layout::Element, public SafeArea {
public:
    Edge edge = Edge::Bottom;
    double length = 0; // without a bar

    Visual const &scroll() const override {
        return inner().scroll();
    }

protected:
    Size pick_size(Proposal proposal) override;
    void place_children(Proposal proposal,
                        Size size) override;

private:
    SafeArea &inner() const;

    /// Gives the insets to the inner element, and returns the length of this one.
    double inset(std::optional<double> width);
};

/// The part around the content of a SafeAreaInset. It keeps the clicks away from the Scroll behind it.
class BarElement : public layout::WrapperElement, public ContainerPart {
public:
    Hits hits() const override {
        return Hits::All;
    }
    bool takes_press() const override {
        return true;
    }
    bool press(Pointer const &) override {
        return true;
    }

    Visual const *scroll = nullptr; // the one behind the bar

    /// True if a bar at `pointer` covers `visual`. `pointer` is a place in the window.
    static bool covers(Visual const &visual,
                       Point pointer);
};

} // namespace composi::ui
