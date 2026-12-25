#pragma once

#include "composi/ui/widgets.hpp"

namespace controls {

using namespace composi;
using namespace composi::ui;

inline constexpr Color kGray{0.5, 0.5, 0.5};
inline constexpr Color kFocus{0.3, 0.6, 1};
inline constexpr Color kClear{0, 0, 0, 0};

// A style of the app for each type of control. The library keeps the click, the keys, and the role for VoiceOver.
extern ButtonStyle const pill_button_style;
extern ToggleStyle const checkbox_toggle_style;
extern SliderStyle const thick_slider_style;
extern PickerStyle const radio_picker_style;
extern ProgressViewStyle const block_progress_view_style;

} // namespace controls
