composi_add_package(win32 DEPS composi::ui
  windowsapp comctl32 d2d1 d3d11 dwmapi dwrite dxgi dxguid gdi32 imm32 ole32 oleaut32 shell32 shlwapi uiautomationcore user32 uuid uxtheme windowscodecs)

# C++/WinRT is slow to read, and each file needs it.
target_precompile_headers(composi_win32 PRIVATE src/win32.hpp)

# The tests look into the package.
if(BUILD_TESTING)
  target_include_directories(composi_win32_tests PRIVATE src)
endif()
