# compose_add_package(<name> [OBJECT] [DEPS <target>...])
#
# Defines the library compose_<name> (alias compose::<name>) from include/ and src/, and the test
# binary compose_<name>_tests from test/. Objective-C++ files (.mm) use ARC. CTest gives each test the label <name>.
#
# With OBJECT, the code goes into each library that links this one directly. Use it for a package that calls functions of the
# library above it, because a linker reads two static libraries only once. It has no test binary, because it cannot link alone.

if(BUILD_TESTING)
  include(FetchContent)
  include(GoogleTest)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  FetchContent_Declare(googletest
    URL https://github.com/google/googletest/releases/download/v1.17.0/googletest-1.17.0.tar.gz
    URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
    SYSTEM)
  FetchContent_MakeAvailable(googletest)
endif()

function(compose_add_package name)
  cmake_parse_arguments(PARSE_ARGV 1 arg "OBJECT" "" "DEPS")
  set(target compose_${name})

  file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/src/*.mm")
  if(arg_OBJECT)
    add_library(${target} OBJECT ${sources})
  else()
    add_library(${target} ${sources})
  endif()
  add_library(compose::${name} ALIAS ${target})
  if(IS_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_include_directories(${target} PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
  endif()
  target_compile_features(${target} PUBLIC cxx_std_23)
  target_link_libraries(${target} PUBLIC ${arg_DEPS})
  compose_enable_warnings(${target})

  if(BUILD_TESTING AND NOT arg_OBJECT)
    file(GLOB_RECURSE tests CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/test/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/test/*.mm")
    add_executable(${target}_tests ${tests})
    target_include_directories(${target}_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/test")
    target_link_libraries(${target}_tests PRIVATE compose::${name} GTest::gtest_main)
    compose_enable_warnings(${target}_tests)
    gtest_discover_tests(${target}_tests PROPERTIES LABELS ${name})
  endif()
endfunction()

function(compose_enable_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
  endif()
endfunction()
