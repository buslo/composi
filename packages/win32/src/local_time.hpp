#pragma once

#include "win32.hpp"

#include <chrono>

namespace composi::ui {

/// A date in the time zone of the system, and back.
SYSTEMTIME to_local(std::chrono::sys_seconds date);
std::chrono::sys_seconds from_local(SYSTEMTIME const &local);

} // namespace composi::ui
