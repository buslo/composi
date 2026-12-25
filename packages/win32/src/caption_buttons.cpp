#include "caption_buttons.hpp"

#include <cmath>
#include <cstddef>
#include <utility>

namespace composi::ui {
namespace {

constexpr std::array<LRESULT, 3> kButtons{
    HTMINBUTTON,
    HTMAXBUTTON,
    HTCLOSE,
};

} // namespace

CaptionButtons::CaptionButtons()
    : container_(Graphics::get().compositor().CreateContainerVisual()) {
    for (Surface const &surface : surfaces_) {
        container_.Children().InsertAtTop(surface.sprite());
    }
}

void CaptionButtons::place(Rect const &rect,
                           double scale,
                           bool is_maximized) {
    bool const same = rect == rect_ && scale == scale_ && is_maximized == is_maximized_;
    rect_ = rect;
    scale_ = scale;
    is_maximized_ = is_maximized;
    if (!same) {
        redraw();
    }
}

void CaptionButtons::redraw() {
    for (std::size_t i = 0; i < kButtons.size(); ++i) {
        draw(i);
    }
}

std::optional<LRESULT> CaptionButtons::hit(Point at) const {
    if (!contains(rect_, at)) {
        return std::nullopt;
    }
    return kButtons[static_cast<std::size_t>((at.x - rect_.origin.x) / rect_.size.width * 3)];
}

void CaptionButtons::set_hovered(std::optional<LRESULT> button) {
    auto const old = std::exchange(hovered_, button);
    for (std::size_t i = 0; i < kButtons.size() && old != button; ++i) {
        if (old == kButtons[i] || button == kButtons[i]) {
            draw(i);
        }
    }
}

void CaptionButtons::draw(std::size_t index) {
    double const left = std::round((rect_.origin.x + rect_.size.width * static_cast<double>(index) / 3) * scale_);
    double const right = std::round((rect_.origin.x + rect_.size.width * static_cast<double>(index + 1) / 3) * scale_);
    float2 const size{
        static_cast<float>(right - left),
        static_cast<float>(std::round(rect_.size.height * scale_)),
    };
    if (size.x <= 0 || size.y <= 0) {
        return;
    }
    auto const sprite = surfaces_[index].sprite();
    sprite.Offset({
        static_cast<float>(left),
        static_cast<float>(std::round(rect_.origin.y * scale_)),
        0,
    });
    sprite.Size(size);
    surfaces_[index].draw(
       {static_cast<LONG>(size.x), static_cast<LONG>(size.y)},
       [&](ID2D1DeviceContext5 &context) {
           bool const lit = hovered_ == kButtons[index];
           bool const is_close = kButtons[index] == HTCLOSE;
           // The app can have any color behind the buttons, so a gray that is visible on each one.
           com_ptr<ID2D1SolidColorBrush> brush;
           winrt::check_hresult(context.CreateSolidColorBrush(
              is_close ? D2D1::ColorF(0.77F, 0.17F, 0.11F) : D2D1::ColorF(0.5F, 0.5F, 0.5F, 0.25F),
              brush.put()));
           if (lit) {
               context.Clear(brush->GetColor());
           }
           brush->SetColor(lit && is_close ? D2D1::ColorF(1, 1, 1) : D2D1::ColorF(0.5F, 0.5F, 0.5F));
           auto const line = static_cast<float>(std::max(1.0, std::round(scale_)));
           auto const half = static_cast<float>(std::round(5 * scale_));
           float const x = std::floor(size.x / 2) + (static_cast<int>(line) % 2 != 0 ? 0.5F : 0);
           float const y = std::floor(size.y / 2) + (static_cast<int>(line) % 2 != 0 ? 0.5F : 0);
           if (is_close) {
               context.DrawLine(
                  {x - half, y - half},
                  {x + half, y + half},
                  brush.get(),
                  line);
               context.DrawLine(
                  {x - half, y + half},
                  {x + half, y - half},
                  brush.get(),
                  line);
           } else if (kButtons[index] == HTMINBUTTON) {
               context.DrawLine(
                  {x - half, y},
                  {x + half, y},
                  brush.get(),
                  line);
           } else if (!is_maximized_) {
               context.DrawRectangle(
                  D2D1_RECT_F{
                      x - half,
                      y - half,
                      x + half,
                      y + half,
                  },
                  brush.get(),
                  line);
           } else {
               float const step = std::round(half / 2);
               context.DrawRectangle(
                  D2D1_RECT_F{
                      x - half,
                      y - half + step,
                      x + half - step,
                      y + half,
                  },
                  brush.get(),
                  line);
               context.DrawLine(
                  {x - half + step, y - half},
                  {x + half, y - half},
                  brush.get(),
                  line);
               context.DrawLine(
                  {x + half, y - half},
                  {x + half, y + half - step},
                  brush.get(),
                  line);
           }
       });
}

} // namespace composi::ui
