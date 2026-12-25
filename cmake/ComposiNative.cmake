# composi_link_native(<target>)
#
# Links a program to the package that shows windows on this system: appkit on macOS, and win32 on Windows.
function(composi_link_native target)
  if(APPLE)
    target_link_libraries(${target} PRIVATE composi::appkit)
  elseif(WIN32)
    target_link_libraries(${target} PRIVATE composi::win32)
    # A program with windows and without a console, that still starts at main().
    target_link_options(${target} PRIVATE "LINKER:/subsystem:windows" "LINKER:/entry:mainCRTStartup")
  else()
    message(FATAL_ERROR "composi has no package that shows windows on this system")
  endif()
endfunction()
