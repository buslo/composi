#pragma once

#include "compose/appkit/widgets.hpp"

namespace controls {

using namespace compose;
using namespace compose::appkit;

// A style of the app for each type of control. The library keeps the click, the keys, and the role for VoiceOver.
extern ButtonStyle const pill_button_style;
extern ToggleStyle const checkbox_toggle_style;
extern SliderStyle const thick_slider_style;
extern PickerStyle const radio_picker_style;
extern ProgressViewStyle const block_progress_view_style;

} // namespace controls
