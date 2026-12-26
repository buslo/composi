add_executable(composi_example_chat
  main.cpp
  model.cpp
  server.cpp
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
target_include_directories(composi_example_chat PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(composi_example_chat PRIVATE composi::query)
composi_add_app(composi_example_chat NAME "Chat" ID "example.chat" ICON icon.png)
composi_enable_warnings(composi_example_chat)

# The icons are from Lucide, https://lucide.dev. Their license is in assets/icons.
composi_add_assets(composi_example_chat assets)
