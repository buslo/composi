find_package(Threads REQUIRED)

composi_add_package(query DEPS composi::composition Threads::Threads)
