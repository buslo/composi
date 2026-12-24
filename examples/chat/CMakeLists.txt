add_executable(compose_example_chat main.cpp)
target_link_libraries(compose_example_chat PRIVATE compose::appkit)
compose_enable_warnings(compose_example_chat)

# Image() looks in the folder of the program.
configure_file(sunset.jpg sunset.jpg COPYONLY)
