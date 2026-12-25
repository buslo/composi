#pragma once

#include "motion_values.hpp"

namespace composi::ui {

/// A brush whose color can move.
struct ColorBrush {
    wuc::CompositionColorBrush brush = Graphics::get().compositor().CreateColorBrush();
    Moving<WinColor> color;
    void set(Color const &next,
             Motion motion) {
        color.write(
           brush,
           L"Color",
           native(next),
           motion,
           [&](WinColor value) {
               brush.Color(value);
           });
    }
};

/// A rectangle with round corners that can move.
struct RoundRect {
    wuc::CompositionRoundedRectangleGeometry geometry = Graphics::get().compositor().CreateRoundedRectangleGeometry();
    Moving<float2> offset;
    Moving<float2> size;
    Moving<float2> corner;
    void set(float2 at,
             float2 length,
             float radius,
             Motion motion) {
        offset.write(
           geometry,
           L"Offset",
           at,
           motion,
           [&](float2 value) {
               geometry.Offset(value);
           });
        size.write(
           geometry,
           L"Size",
           length,
           motion,
           [&](float2 value) {
               geometry.Size(value);
           });
        corner.write(
           geometry,
           L"CornerRadius",
           {radius, radius},
           motion,
           [&](float2 value) {
               geometry.CornerRadius(value);
           });
    }
};

} // namespace composi::ui
