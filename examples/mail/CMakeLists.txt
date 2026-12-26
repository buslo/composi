add_executable(composi_example_mail
  main.cpp
  mail_text.cpp
  mailbox.cpp
  model.cpp
  server.cpp
  theme.cpp
  components/avatar.cpp
  components/icon.cpp
  components/icon_button.cpp
  components/mail_list.cpp
  components/problem_page.cpp
  components/reader.cpp
  components/sidebar.cpp
  screens/editor.cpp
  screens/mail_screen.cpp
  screens/tray_screen.cpp
)
target_include_directories(composi_example_mail PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(composi_example_mail PRIVATE composi::query)
composi_add_app(composi_example_mail NAME "Heron" ID "example.heron" ICON icon.png LINKS heron)
composi_enable_warnings(composi_example_mail)

# The icons are from Lucide, https://lucide.dev. Their license is in assets/icons.
composi_add_assets(composi_example_mail assets)
