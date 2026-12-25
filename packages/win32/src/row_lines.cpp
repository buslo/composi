#include "composi/ui/platform/row_lines.hpp"

#include "visual.hpp"

#include "composi/layout/node.hpp"

#include <cmath>
#include <memory>
#include <unordered_map>
#include <utility>

namespace composi::ui {
namespace {

/// Each line has a visual, so that it can move with its row.
class VisualLinesElement : public RowLinesElement, public ContainerPart {
public:
    Hits hits() const override {
        return Hits::Nothing;
    }

protected:
    void placed(Motion motion) override {
        auto old = std::exchange(lines_, {});
        for (Line const &line : lines) {
            auto node = old.extract(line.row);
            LineVisual shown = node.empty() ? make_line() : std::move(node.mapped());
            float3 const at{
                0,
                std::round(pixels(line.place)),
                0,
            };
            shown.offset.write(
               shown.sprite,
               L"Offset",
               at,
               motion,
               [&](float3 value) {
                   shown.sprite.Offset(value);
               });
            shown.sprite.Size({pixels(rect().size.width), 1});
            lines_.emplace(line.row, std::move(shown));
        }
        for (auto const &[row, line] : old) {
            visual().Children().Remove(line.sprite);
        }
    }

private:
    struct LineVisual {
        wuc::SpriteVisual sprite{nullptr};
        Moving<float3> offset;
    };
    LineVisual make_line() const {
        wuc::Compositor const &compositor = Graphics::get().compositor();
        LineVisual line{compositor.CreateSpriteVisual(), {}};
        line.sprite.Brush(compositor.CreateColorBrush(native(Color{0.5, 0.5, 0.5, 0.3}))); // visible on a light and on a dark window
        visual().Children().InsertAtTop(line.sprite);
        return line;
    }
    std::unordered_map<layout::Element const *, LineVisual> lines_; // by row
};

struct RowLinesNode : layout::LayoutNode {
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<VisualLinesElement>();
    }
};

} // namespace

NodePtr row_lines() {
    return std::make_shared<RowLinesNode>();
}

} // namespace composi::ui
