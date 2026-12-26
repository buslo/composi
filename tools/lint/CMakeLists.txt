# composi_lint, which checks how the code uses composi. It needs libclang, which comes with Xcode and with LLVM.
# The headers in vendor/ are from LLVM 21, because Xcode has only the library.

get_filename_component(compiler "${CMAKE_CXX_COMPILER}" REALPATH)
if(APPLE)
  execute_process(COMMAND xcrun -f clang OUTPUT_VARIABLE compiler OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
endif()
get_filename_component(toolchain "${compiler}/../.." ABSOLUTE)
find_library(COMPOSI_LIBCLANG NAMES clang libclang HINTS "${toolchain}/lib")
if(NOT COMPOSI_LIBCLANG)
  message(STATUS "composi_lint: there is no libclang, so the linter is not a part of this build")
  return()
endif()

file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
list(REMOVE_ITEM sources "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp")
add_library(composi_lint_rules STATIC ${sources})
target_include_directories(composi_lint_rules PUBLIC src)
target_include_directories(composi_lint_rules SYSTEM PUBLIC vendor)
target_link_libraries(composi_lint_rules PUBLIC "${COMPOSI_LIBCLANG}")
composi_enable_warnings(composi_lint_rules)

# Windows has no RPATH, so each program gets a copy of the DLL. The copy does not find the headers of clang, and the code gives it their folder.
if(WIN32)
  find_file(COMPOSI_LIBCLANG_DLL libclang.dll HINTS "${toolchain}/bin" REQUIRED)
  execute_process(COMMAND "${CMAKE_CXX_COMPILER}" -print-resource-dir OUTPUT_VARIABLE resources OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
  file(TO_CMAKE_PATH "${resources}" resources)
  target_compile_definitions(composi_lint_rules PRIVATE COMPOSI_CLANG_RESOURCES="${resources}")
  add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/libclang.dll"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${COMPOSI_LIBCLANG_DLL}" "${CMAKE_CURRENT_BINARY_DIR}/libclang.dll"
    DEPENDS "${COMPOSI_LIBCLANG_DLL}"
    VERBATIM)
  add_custom_target(composi_lint_dll DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/libclang.dll")
  add_dependencies(composi_lint_rules composi_lint_dll)
endif()

get_filename_component(libclang_folder "${COMPOSI_LIBCLANG}" DIRECTORY)
add_executable(composi_lint src/main.cpp)
target_link_libraries(composi_lint PRIVATE composi_lint_rules)
set_target_properties(composi_lint PROPERTIES BUILD_RPATH "${libclang_folder}")
composi_enable_warnings(composi_lint)

if(BUILD_TESTING)
  if(APPLE)
    execute_process(COMMAND xcrun --show-sdk-path OUTPUT_VARIABLE sdk OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
  endif()
  add_executable(composi_lint_tests test/rules_test.cpp)
  target_link_libraries(composi_lint_tests PRIVATE composi_lint_rules GTest::gtest_main)
  target_compile_definitions(composi_lint_tests PRIVATE COMPOSI_ROOT="${PROJECT_SOURCE_DIR}" COMPOSI_SDK="${sdk}")
  set_target_properties(composi_lint_tests PROPERTIES BUILD_RPATH "${libclang_folder}")
  composi_enable_warnings(composi_lint_tests)
  gtest_discover_tests(composi_lint_tests PROPERTIES LABELS lint)

  # The code of this repository follows the rules.
  file(RELATIVE_PATH build "${PROJECT_SOURCE_DIR}" "${PROJECT_BINARY_DIR}")
  add_test(NAME Lint.Repository COMMAND composi_lint "--build=${build}" WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
  set_tests_properties(Lint.Repository PROPERTIES LABELS lint)
endif()
