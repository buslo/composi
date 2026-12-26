#pragma once

#include "composi/ui/settings.hpp"

#include <map>
#include <optional>
#include <string>
#include <string_view>

/// The JSON of a settings file: one object, with a plain value for each key.
namespace composi::ui {

using SettingValues = std::map<std::string, detail::SettingValue>;

std::string write_settings(SettingValues const &values);

/// Returns nothing if the text has an error, or an array or an object as a value.
std::optional<SettingValues> read_settings(std::string_view text);

} // namespace composi::ui
