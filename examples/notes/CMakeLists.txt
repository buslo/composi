add_executable(composi_example_notes
  main.cpp
  model.cpp
  style.cpp
  components/empty_page.cpp
  components/icon_button.cpp
  components/title_bar.cpp
  screens/folder_list.cpp
  screens/new_note.cpp
  screens/note_editor.cpp
  screens/note_list.cpp
)
target_include_directories(composi_example_notes PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
composi_add_app(composi_example_notes NAME "Notebook" ID "example.notes" ICON icon.png FILES txt)
composi_enable_warnings(composi_example_notes)

# The icons are from Lucide, https://lucide.dev. Their license is in assets/icons.
composi_add_assets(composi_example_notes assets)
