#include "composi/ui/split_view.hpp"

#include "composi/ui/platform/component.hpp"
#include "split_panes.hpp"

#include "composi/layout/node.hpp"
#include "composi/reactive/remember.hpp"
#include "composi/ui/widgets.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <memory>
#include <optional>
#include <utility>

namespace composi::ui {
namespace {

constexpr double kLine = 1;
constexpr double kHandle = 9; // the part around the line that takes the drag
constexpr double kStep = 10;  // for VoiceOver

/// What the drag needs from the last layout.
struct Placed {
    double length = 0; // of the sized pane
    double min = 0;    // the limits in the current space
    double max = 0;
    double pressed = 0; // the length at the press
    double line = 0;    // the place of the line
};

/// Its children are the first pane, the second pane, the line, and the handle. Collapsed panes have no line and no handle.
/// A hidden pane has no handle, but its line stays just outside of the split view, so an Animated moves it together with the edge of the pane.
class SplitElement : public Element {
public:
    double length = 0;
    SplitViewOptions options;
    std::shared_ptr<Placed> placed;
    bool collapsed = false; // each pane has the whole space

protected:
    Size pick_size(Proposal proposal) override {
        if (proposal.width && proposal.height) {
            return {*proposal.width, *proposal.height};
        }
        // Without an offer, each pane has its ideal size.
        std::optional<double> const across = horizontal() ? proposal.height : proposal.width;
        double const own = options.hidden ? 0 : std::clamp(length, options.min, std::max(options.min, options.max));
        Size const sized = pane(true).measure(offer(own, across));
        Size const rest = pane(false).measure(offer(std::nullopt, across));
        double const along = own + line() + std::max(options.min_rest, horizontal() ? rest.width : rest.height);
        Size const ideal = horizontal() ? Size{along, std::max(sized.height, rest.height)} : Size{std::max(sized.width, rest.width), along};
        return {proposal.width.value_or(ideal.width), proposal.height.value_or(ideal.height)};
    }

    void place_children(Proposal,
                        Size size) override {
        double const along = horizontal() ? size.width : size.height;
        double const across = horizontal() ? size.height : size.width;
        if (collapsed) {
            children()[0]->place({}, offer(along, across));
            children()[1]->place({}, offer(along, across));
            return;
        }
        placed->max = std::max(0.0, std::min(options.max, along - kLine - options.min_rest));
        placed->min = std::min(options.min, placed->max);
        placed->length = options.hidden ? 0 : std::clamp(length, placed->min, placed->max);
        double const rest = std::max(0.0, along - line() - placed->length);
        double const first = options.sized == Pane::First ? placed->length : rest;
        double const second = options.sized == Pane::First ? rest : placed->length;
        children()[0]->place({}, offer(first, across));
        children()[1]->place(at(first + line()), offer(second, across));
        placed->line = options.hidden && options.sized == Pane::First ? -kLine : first;
        children()[2]->place({}, offer(along, across));
        if (!options.hidden) {
            children()[3]->place(at(first + (kLine - kHandle) / 2), offer(kHandle, across));
        }
    }

private:
    double line() const {
        return options.hidden ? 0 : kLine;
    }
    bool horizontal() const {
        return options.axis == Axis::Horizontal;
    }
    Element &pane(bool sized) {
        return *children()[(options.sized == Pane::First) == sized ? 0 : 1];
    }
    Point at(double along) const {
        return horizontal() ? Point{along, 0} : Point{0, along};
    }
    Proposal offer(std::optional<double> along,
                   std::optional<double> across) const {
        return horizontal() ? Proposal{along, across} : Proposal{across, along};
    }
};

struct SplitNode : LayoutNode {
    double length;
    SplitViewOptions options;
    std::shared_ptr<Placed> placed;
    bool collapsed;
    NodeBuilder parts; // declares the children
    SplitNode(double l,
              SplitViewOptions o,
              std::shared_ptr<Placed> p,
              bool s,
              NodeBuilder c)
        : length(l),
          options(o),
          placed(std::move(p)),
          collapsed(s),
          parts(std::move(c)) {}
    NodeList build_content() const override {
        return parts.build();
    }
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<SplitElement>();
    }
    void update(Element &element) const override {
        auto &split = static_cast<SplitElement &>(element);
        split.length = length;
        split.options = options;
        split.placed = placed;
        split.collapsed = collapsed;
    }
};

/// Fills the split view, and places the line in it. The line keeps its width in each place, because a thinner line looks pale.
class LineElement : public Element {
public:
    Axis axis = Axis::Horizontal;
    std::shared_ptr<Placed> placed;

protected:
    Size pick_size(Proposal proposal) override {
        return {proposal.width.value_or(0), proposal.height.value_or(0)};
    }
    void place_children(Proposal,
                        Size size) override {
        if (axis == Axis::Horizontal) {
            children()[0]->place({placed->line, 0}, {kLine, size.height});
        } else {
            children()[0]->place({0, placed->line}, {size.width, kLine});
        }
    }
};

struct LineNode : LayoutNode {
    Axis axis;
    std::shared_ptr<Placed> placed;
    NodeBuilder line;
    LineNode(Axis a,
             std::shared_ptr<Placed> p,
             NodeBuilder l)
        : axis(a),
          placed(std::move(p)),
          line(std::move(l)) {}
    NodeList build_content() const override {
        return line.build();
    }
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<LineElement>();
    }
    void update(Element &element) const override {
        auto &own = static_cast<LineElement &>(element);
        own.axis = axis;
        own.placed = placed;
    }
};

/// Both panes have the same type here, so each one keeps its place. The component is the outermost node of the content,
/// so a Transition in the content works.
void pane(NodeBuilder const &content,
          bool hidden) {
    Box([=] {
        if (!hidden) {
            BuildContext::emit(std::make_shared<ComponentNode>(content.body(), content.identity()));
        }
    }) | Frame{kInfinity, kInfinity};
}

} // namespace

Chain SplitView(State<double> length,
                NodeBuilder first,
                NodeBuilder second) {
    return SplitView(
       std::move(length),
       {},
       std::move(first),
       std::move(second));
}

Chain SplitView(State<double> length,
                SplitViewOptions options,
                NodeBuilder first,
                NodeBuilder second) {
    return split_panes(
       std::move(length),
       options,
       false,
       [=] {
           pane(first, options.hidden && options.sized == Pane::First);
       },
       [=] {
           pane(second, options.hidden && options.sized == Pane::Second);
       });
}

Chain split_panes(State<double> length,
                  SplitViewOptions options,
                  bool collapsed,
                  NodeBuilder first,
                  NodeBuilder second) {
    return component([=] {
        std::shared_ptr<Placed> const placed = remember([] {
            return std::make_shared<Placed>();
        });
        bool const horizontal = options.axis == Axis::Horizontal;
        auto const move_to = [=](double next) {
            length = std::clamp(
               next,
               placed->min,
               placed->max);
        };
        auto const drag_line = [=](Drag const &drag) {
            if (drag.phase == DragPhase::Begin) {
                placed->pressed = placed->length;
                return;
            }
            double const moved = horizontal ? drag.at.x - drag.start.x : drag.at.y - drag.start.y;
            move_to(placed->pressed + (options.sized == Pane::First ? moved : -moved));
        };
        NodeBuilder const parts = [=] {
            first();
            second();
            if (collapsed) {
                return;
            }
            Chain{std::make_shared<LineNode>(
               options.axis,
               placed,
               [=] {
                   Fill(Rectangle{}, options.line.current());
               })}
               | Clip{Rectangle{}};
            if (options.hidden) {
                return;
            }
            Fill(Rectangle{}, Color{0, 0, 0, 0})
               | OnDrag{drag_line}
               | Cursor{horizontal ? CursorShape::ResizeHorizontal : CursorShape::ResizeVertical}
               | Accessibility{
                   .role = Role::Splitter,
                   .value = std::format("{:.0f}", *length),
                   .on_step = [=](int steps) {
                       move_to(placed->length + steps * kStep);
                   },
               };
        };
        BuildContext::emit(std::make_shared<SplitNode>(
           *length,
           options,
           placed,
           collapsed,
           parts));
    });
}

} // namespace composi::ui
