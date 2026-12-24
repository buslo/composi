add_executable(compose_example_chat main.cpp)
target_link_libraries(compose_example_chat PRIVATE compose::appkit)
compose_enable_warnings(compose_example_chat)

# Image() looks in the folder of the program.
configure_file(sunset.jpg sunset.jpg COPYONLY)

# From Lucide, https://lucide.dev. The license is in the same folder.
file(GLOB icons CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" icons/*.svg)
foreach(icon IN LISTS icons)
  configure_file(${icon} ${icon} COPYONLY)
endforeach()
