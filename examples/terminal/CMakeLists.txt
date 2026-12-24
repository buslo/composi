find_package(Threads REQUIRED)

add_executable(compose_example_terminal main.cpp widgets.cpp screen.cpp run.cpp)
target_link_libraries(compose_example_terminal PRIVATE compose::composition Threads::Threads)
compose_enable_warnings(compose_example_terminal)
