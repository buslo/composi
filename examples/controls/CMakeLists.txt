add_executable(compose_example_controls main.cpp)
target_link_libraries(compose_example_controls PRIVATE compose::appkit)
compose_enable_warnings(compose_example_controls)

# The icons are from Lucide, https://lucide.dev. Their license is in assets/icons.
compose_add_assets(compose_example_controls assets)
