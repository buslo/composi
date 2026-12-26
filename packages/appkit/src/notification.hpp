#pragma once

namespace composi::ui {

/// Gets the clicks on the notifications. Call it before NSApp runs, because a click can start the app.
void start_notifications();

} // namespace composi::ui
