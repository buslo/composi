#pragma once

/// The links and the files that another app gives to this one, for composi_add_app() with LINKS or FILES.
namespace composi::ui {

/// Registers the links and the files, and reads the ones of the command line. Call it before the first window.
/// Returns false if the app runs already. That process then has them, and this one must end.
bool start_opening();

/// Gives the links and the files of the command line to the app. Call it before the loop starts.
void open_arguments();

} // namespace composi::ui
