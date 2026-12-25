add_executable(compose_example_mail
  main.cpp
  model.cpp
  theme.cpp
  components/avatar.cpp
  components/icon.cpp
  components/icon_button.cpp
  components/mail_list.cpp
  components/reader.cpp
  components/sidebar.cpp
  screens/editor.cpp
  screens/mail_screen.cpp
)
target_include_directories(compose_example_mail PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(compose_example_mail PRIVATE compose::appkit)
compose_enable_warnings(compose_example_mail)

# The icons are from Lucide, https://lucide.dev. Their license is in assets/icons.
compose_add_assets(compose_example_mail assets)
