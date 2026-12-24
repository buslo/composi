find_package(Threads REQUIRED)

compose_add_package(tui DEPS compose::composition Threads::Threads)
