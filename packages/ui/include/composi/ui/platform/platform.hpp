#pragma once

#include "composi/ui/menu.hpp"
#include "composi/ui/style.hpp"

#include <filesystem>
#include <functional>
#include <string>

/// What our own controls need from the system. Their .cpp files have no other platform code.
namespace composi::ui {

/// The accent color of the system settings, at this moment.
Color accent_color();

/// The light or dark mode of the system settings, at this moment. An app reads the Local system_appearance.
Appearance read_system_appearance();

/// The keys as a menu shows them: "⇧⌘S".
std::string shortcut_label(Shortcut const &shortcut);

/// The keys that go back in a NavigationStack.
Shortcut back_shortcut();

/// For an element that finds out in a layout that its content must be another one: `write` changes a State.
/// The app runs it after the layout, and then runs the components and the layout again before the user sees the window.
void after_layout(std::function<void()> write);

/// Runs the functions of after_layout(). Returns false if there were none.
bool run_after_layout();

/// Runs `task` after a time. Only the UI thread can call it.
void run_after(double seconds,
               std::function<void()> task);

/// Tells VoiceOver or Narrator to read a text now. An urgent one interrupts the text before it.
void announce(std::string const &text,
              bool urgent);

/// The folder of the user where each app keeps its data.
std::filesystem::path app_data_folder();

/// Writes the changes of each SettingsStore. The platform calls it at the end of run().
void save_all_settings();

} // namespace composi::ui
