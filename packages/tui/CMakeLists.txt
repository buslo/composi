find_package(Threads REQUIRED)

composi_add_package(tui DEPS composi::composition Threads::Threads)
