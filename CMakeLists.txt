cmake_minimum_required(VERSION 3.25)

# On Windows, CMake prefers the compiler of Visual Studio. This project uses only clang.
if(CMAKE_HOST_WIN32 AND NOT DEFINED CMAKE_CXX_COMPILER AND NOT DEFINED CMAKE_TOOLCHAIN_FILE AND NOT DEFINED ENV{CXX})
  set(CMAKE_CXX_COMPILER clang++)
endif()

project(composi VERSION 0.1.0 LANGUAGES CXX)

if(WIN32 AND NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  message(FATAL_ERROR "composi needs clang on Windows, but CMake found ${CMAKE_CXX_COMPILER}. Set CXX to clang++, and delete the build folder.")
endif()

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
include(ComposiPackage)
include(ComposiAssets)
include(ComposiNative)

# Add a package after the packages that it depends on.
add_subdirectory(packages/reactive)
add_subdirectory(packages/composition)
add_subdirectory(packages/layout)
add_subdirectory(packages/query)
add_subdirectory(packages/ui)
if(UNIX)
  add_subdirectory(packages/tui)
endif()
if(APPLE)
  add_subdirectory(packages/appkit)
endif()
if(WIN32)
  add_subdirectory(packages/win32)
endif()

option(COMPOSI_BUILD_BENCHMARKS "Build the benchmarks" ${PROJECT_IS_TOP_LEVEL})
if(COMPOSI_BUILD_BENCHMARKS AND APPLE)
  add_subdirectory(benchmarks/appkit)
endif()

option(COMPOSI_BUILD_EXAMPLES "Build the example apps" ${PROJECT_IS_TOP_LEVEL})
if(COMPOSI_BUILD_EXAMPLES AND UNIX)
  add_subdirectory(examples/terminal)
endif()
if(COMPOSI_BUILD_EXAMPLES AND (APPLE OR WIN32))
  add_subdirectory(examples/appkit)
  add_subdirectory(examples/chat)
  add_subdirectory(examples/controls)
  add_subdirectory(examples/mail)
  add_subdirectory(examples/notes)
endif()

option(COMPOSI_BUILD_LINT "Build the linter" ${PROJECT_IS_TOP_LEVEL})
if(COMPOSI_BUILD_LINT AND NOT WIN32)
  add_subdirectory(tools/lint)
endif()
