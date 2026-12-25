#include "composi/ui/platform/row_lines.hpp"

#include "visual.hpp"

#include "composi/layout/node.hpp"

#include <cmath>
#include <memory>
#include <unordered_map>
#include <utility>

namespace composi::ui {
namespace {

/// Each line has a layer, so that it can move with its row.
class LayerLinesElement : public RowLinesElement, public Visual {
public:
    ~LayerLinesElement() override {
        detach(layer_);
    }
    CALayer *layer() const override {
        return layer_;
    }
    NSArray<CALayer *> *parts() const override {
        return layer_.sublayers;
    }
    void placed() override {
        double const scale = layer_.contentsScale;
        auto old = std::exchange(layers_, {});
        for (Line const &line : lines) {
            CALayer *layer = old[line.row];
            old.erase(line.row);
            if (layer == nil) {
                layer = [CALayer layer];
                CGColorRef color = CGColorCreateSRGB(0.5, 0.5, 0.5, 0.3); // visible on a light and on a dark window
                layer.backgroundColor = color;
                CGColorRelease(color);
                [layer_ addSublayer:layer];
            }
            layer.frame = CGRectMake(
               0,
               std::round(line.place * scale) / scale,
               layer_.bounds.size.width,
               1 / scale);
            layers_[line.row] = layer;
        }
        for (auto const &[row, layer] : old) {
            [layer removeFromSuperlayer];
        }
    }

private:
    CALayer *layer_ = [CALayer layer];
    std::unordered_map<layout::Element const *, CALayer *> layers_; // by row
};

struct RowLinesNode : layout::LayoutNode {
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<LayerLinesElement>();
    }
};

} // namespace

NodePtr row_lines() {
    return std::make_shared<RowLinesNode>();
}

} // namespace composi::ui
