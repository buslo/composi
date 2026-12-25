#include "outline.hpp"

#include "graphics.hpp"

#include <windows.graphics.interop.h>

#include <algorithm>
#include <optional>
#include <utility>
#include <variant>

namespace composi::ui {
namespace {

/// Gives a Direct2D geometry to a CompositionPath.
struct GeometrySource : winrt::implements<GeometrySource, winrt::Windows::Graphics::IGeometrySource2D, ABI::Windows::Graphics::IGeometrySource2DInterop> {
    com_ptr<ID2D1Geometry> geometry;
    explicit GeometrySource(com_ptr<ID2D1Geometry> g)
        : geometry(std::move(g)) {}

    HRESULT STDMETHODCALLTYPE GetGeometry(ID2D1Geometry **value) noexcept override {
        geometry.copy_to(value);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE TryGetGeometryUsingFactory(ID2D1Factory *,
                                                         ID2D1Geometry **value) noexcept override {
        *value = nullptr;
        return E_NOTIMPL;
    }
};

com_ptr<ID2D1Geometry> draw_path(Path const &path,
                                 Size size,
                                 double scale) {
    Outline outline;
    path.draw(outline, size);
    com_ptr<ID2D1PathGeometry> geometry;
    winrt::check_hresult(Graphics::get().d2d().CreatePathGeometry(geometry.put()));
    com_ptr<ID2D1GeometrySink> sink;
    winrt::check_hresult(geometry->Open(sink.put()));
    sink->SetFillMode(D2D1_FILL_MODE_WINDING);
    bool is_open = false;
    auto const at = [&](Point point) {
        return D2D1_POINT_2F{
            static_cast<float>(point.x * scale),
            static_cast<float>(point.y * scale),
        };
    };
    auto const end = [&](D2D1_FIGURE_END how) {
        if (std::exchange(is_open, false)) {
            sink->EndFigure(how);
        }
    };
    Point start; // of the figure. A line after a close() starts there again
    auto const begin = [&] {
        if (!std::exchange(is_open, true)) {
            sink->BeginFigure(at(start), D2D1_FIGURE_BEGIN_FILLED);
        }
    };
    for (Outline::Step const &step : outline.steps()) {
        auto const &[a, b, c] = step.points;
        switch (step.kind) {
        case Outline::Kind::Move:
            end(D2D1_FIGURE_END_OPEN);
            start = a;
            break;
        case Outline::Kind::Line:
            begin();
            sink->AddLine(at(a));
            break;
        case Outline::Kind::Curve:
            begin();
            sink->AddBezier({
                at(a),
                at(b),
                at(c),
            });
            break;
        case Outline::Kind::Close:
            end(D2D1_FIGURE_END_CLOSED);
            break;
        }
    }
    end(D2D1_FIGURE_END_OPEN);
    winrt::check_hresult(sink->Close());
    return geometry;
}

} // namespace

std::optional<double> corner_radius(Shape const &shape,
                                    Size size) {
    double const half = std::min(size.width, size.height) / 2;
    if (std::holds_alternative<Rectangle>(shape)) {
        return 0;
    }
    if (auto const *rounded = std::get_if<RoundedRectangle>(&shape)) {
        return std::clamp(
           rounded->radius,
           0.0,
           half);
    }
    if (std::holds_alternative<Path>(shape)) {
        return std::nullopt;
    }
    return half;
}

Rect shape_frame(Shape const &shape,
                 Size size) {
    double const side = std::min(size.width, size.height);
    // The frames move to whole pixels, so a square can lose or get one point on one side.
    if (!std::holds_alternative<Circle>(shape) || std::max(size.width, size.height) - side <= 1) {
        return {{}, size};
    }
    return {{(size.width - side) / 2, (size.height - side) / 2}, {side, side}};
}

com_ptr<ID2D1Geometry> make_geometry(Shape const &shape,
                                     Size size,
                                     double scale) {
    auto const radius = corner_radius(shape, size);
    if (!radius) {
        return draw_path(
           std::get<Path>(shape),
           size,
           scale);
    }
    Rect const frame = shape_frame(shape, size);
    auto const pixels = [&](double points) {
        return static_cast<float>(points * scale);
    };
    com_ptr<ID2D1RoundedRectangleGeometry> geometry;
    D2D1_RECT_F const rect{
        pixels(frame.origin.x),
        pixels(frame.origin.y),
        pixels(frame.origin.x + frame.size.width),
        pixels(frame.origin.y + frame.size.height),
    };
    winrt::check_hresult(Graphics::get().d2d().CreateRoundedRectangleGeometry(
       D2D1_ROUNDED_RECT{
           rect,
           pixels(*radius),
           pixels(*radius),
       },
       geometry.put()));
    return geometry;
}

wuc::CompositionGeometry make_composition_geometry(Shape const &shape,
                                                   Size size,
                                                   double scale) {
    return Graphics::get().compositor().CreatePathGeometry(wuc::CompositionPath(winrt::make<GeometrySource>(make_geometry(
       shape,
       size,
       scale))));
}

} // namespace composi::ui
