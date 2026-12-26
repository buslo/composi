add_executable(composi_example_controls
  main.cpp
  styles.cpp
  components/color_strip.cpp
  screens/file_table.cpp
  screens/long_list.cpp
  screens/password_sheet.cpp
  screens/settings.cpp
)
target_include_directories(composi_example_controls PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(composi_example_controls PRIVATE composi::query)
composi_add_app(composi_example_controls NAME "Controls" ID "example.controls" ICON icon.png)
composi_enable_warnings(composi_example_controls)

# The icons are from Lucide, https://lucide.dev. Their license is in assets/icons.
composi_add_assets(composi_example_controls assets)
