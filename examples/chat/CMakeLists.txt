add_executable(compose_example_chat
  main.cpp
  model.cpp
  theme.cpp
  components/avatar.cpp
  components/badge.cpp
  components/composer.cpp
  components/icon.cpp
  components/member_list.cpp
  components/message_list.cpp
  components/message_row.cpp
  components/server_rail.cpp
  components/sidebar.cpp
  screens/chat_screen.cpp
)
target_include_directories(compose_example_chat PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(compose_example_chat PRIVATE compose::appkit)
compose_enable_warnings(compose_example_chat)

# The icons are from Lucide, https://lucide.dev. Their license is in assets/icons.
compose_add_assets(compose_example_chat assets)
