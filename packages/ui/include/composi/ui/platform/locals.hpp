#pragma once

#include "composi/composition/local.hpp"
#include "composi/ui/style.hpp"

#include <optional>
#include <string>

/// The Local values that more than one source file reads.
namespace composi::ui {

inline Local<double> const font_size{13};

/// The color of the texts and the icons from the nearest Foreground. Without one, it follows the light or dark mode of the system.
inline Local<std::optional<ColorStyle>> const foreground{std::nullopt};

/// The title of the LabeledContent or the Toggle around a control, for VoiceOver. Empty outside of them.
inline Local<std::string> const control_label{""};

/// The label and the hint of an Accessibility without a role. The nearest one wins.
inline Local<std::string> const accessibility_label{""};
inline Local<std::string> const accessibility_hint{""};

/// True for the content of a LabeledContent, which is at the right edge.
inline Local<bool> const align_right{false};

/// True inside a Disabled.
inline Local<bool> const is_disabled{false};

/// True for the content of a Section.
inline Local<bool> const in_section{false};

} // namespace composi::ui
