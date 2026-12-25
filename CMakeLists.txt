cmake_minimum_required(VERSION 3.25)

project(compose VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(APPLE)
  enable_language(OBJCXX)
  set(CMAKE_OBJCXX_STANDARD 23)
  set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
  set(CMAKE_OBJCXX_EXTENSIONS OFF)
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include(CTest)
include(ComposePackage)
include(ComposeAssets)

# Add a package after the packages that it depends on.
add_subdirectory(packages/reactive)
add_subdirectory(packages/composition)
add_subdirectory(packages/layout)
add_subdirectory(packages/ui)
if(UNIX)
  add_subdirectory(packages/tui)
endif()
if(APPLE)
  add_subdirectory(packages/appkit)
endif()

option(COMPOSE_BUILD_BENCHMARKS "Build the benchmarks" ${PROJECT_IS_TOP_LEVEL})
if(COMPOSE_BUILD_BENCHMARKS AND APPLE)
  add_subdirectory(benchmarks/appkit)
endif()

option(COMPOSE_BUILD_EXAMPLES "Build the example apps" ${PROJECT_IS_TOP_LEVEL})
if(COMPOSE_BUILD_EXAMPLES AND UNIX)
  add_subdirectory(examples/terminal)
endif()
if(COMPOSE_BUILD_EXAMPLES AND APPLE)
  add_subdirectory(examples/appkit)
  add_subdirectory(examples/chat)
  add_subdirectory(examples/controls)
  add_subdirectory(examples/mail)
endif()
