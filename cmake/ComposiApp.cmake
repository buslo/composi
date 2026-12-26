# composi_add_app(<target> NAME <name> ID <id> [ICON <file.png>] [VERSION <version>] [LINKS <scheme>...] [FILES <extension>...])
#
# Makes a real app from a program with windows, and links the package for this system. Call it before composi_add_assets():
#   add_executable(mail main.cpp)
#   composi_add_app(mail NAME "Heron" ID "com.example.heron" ICON icon.png)
#   composi_add_assets(mail assets)
#
# On macOS, the result is "Heron.app" with a signature for this computer only. On Windows, it is "Heron.exe" with an icon, a version, and a manifest.
# ID is the name of the app for the system, such as for its notifications. Do not change it after the first release.
# ICON is a square PNG with 1024 pixels. VERSION is 1.2.3, and its default is the one of the project.
# LINKS and FILES are for OnOpenLink and OnOpenFiles: "LINKS heron" opens heron://mail/7, and "FILES txt" adds the app to "Open with" of a text file.
# With one of them, the app runs only one time on Windows: a second start gives its link or its files to the first one.
# The target <target>_run builds the app and starts it.

include(ComposiNative)
set(COMPOSI_APP_DIR "${CMAKE_CURRENT_LIST_DIR}/app")

function(composi_add_app target)
  cmake_parse_arguments(PARSE_ARGV 1 APP "" "NAME;ID;ICON;VERSION" "LINKS;FILES")
  if(NOT APP_NAME OR NOT APP_ID)
    message(FATAL_ERROR "composi_add_app: ${target} needs a NAME and an ID")
  endif()
  if(NOT APP_ID MATCHES "^[A-Za-z0-9-]+(\\.[A-Za-z0-9-]+)+$")
    message(FATAL_ERROR "composi_add_app: the ID ${APP_ID} must have parts with letters, digits, and \"-\", and a point between them")
  endif()
  foreach(scheme IN LISTS APP_LINKS)
    if(NOT scheme MATCHES "^[a-z][a-z0-9+.-]+$")
      message(FATAL_ERROR "composi_add_app: the link ${scheme} must have only lowercase letters, digits, \"+\", \"-\", and \".\"")
    endif()
  endforeach()
  foreach(extension IN LISTS APP_FILES)
    if(NOT extension MATCHES "^[A-Za-z0-9_-]+$")
      message(FATAL_ERROR "composi_add_app: write the file type ${extension} without a point, such as \"txt\"")
    endif()
  endforeach()
  if(NOT APP_VERSION)
    set(APP_VERSION "${PROJECT_VERSION}")
  endif()
  if(APP_ICON)
    cmake_path(ABSOLUTE_PATH APP_ICON)
  endif()

  composi_link_native(${target})
  set_target_properties(${target} PROPERTIES OUTPUT_NAME "${APP_NAME}")
  set(folder "${CMAKE_CURRENT_BINARY_DIR}/${target}_app")
  if(APPLE)
    composi_add_mac_app(${target} "${folder}")
  elseif(WIN32)
    composi_add_windows_app(${target} "${folder}")
  endif()

  add_custom_target(${target}_run
    COMMAND "$<TARGET_FILE:${target}>"
    USES_TERMINAL
    VERBATIM)
endfunction()

# These two read the APP_ variables of composi_add_app().

function(composi_add_mac_app target folder)
  set(APP_ICON_KEY "")
  if(APP_ICON)
    set(APP_ICON_KEY "<key>CFBundleIconFile</key>\n    <string>app</string>")
    set(icon "${folder}/app.icns")
    set(images "${folder}/app.iconset")
    set(commands COMMAND "${CMAKE_COMMAND}" -E make_directory "${images}")
    foreach(size IN ITEMS 16 32 128 256 512)
      math(EXPR double "${size} * 2")
      list(APPEND commands
        COMMAND sips -z ${size} ${size} "${APP_ICON}" --out "${images}/icon_${size}x${size}.png" > /dev/null
        COMMAND sips -z ${double} ${double} "${APP_ICON}" --out "${images}/icon_${size}x${size}@2x.png" > /dev/null)
    endforeach()
    add_custom_command(OUTPUT "${icon}" ${commands}
      COMMAND iconutil --convert icns --output "${icon}" "${images}"
      DEPENDS "${APP_ICON}"
      VERBATIM)
    target_sources(${target} PRIVATE "${icon}")
    set_source_files_properties("${icon}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${icon}")
  endif()
  set(APP_OPEN_KEYS "")
  if(APP_LINKS)
    list(TRANSFORM APP_LINKS REPLACE "(.+)" "<string>\\1</string>" OUTPUT_VARIABLE strings)
    string(JOIN "" strings ${strings})
    string(APPEND APP_OPEN_KEYS "<key>CFBundleURLTypes</key>
    <array><dict>
        <key>CFBundleURLName</key><string>${APP_ID}</string>
        <key>CFBundleURLSchemes</key><array>${strings}</array>
    </dict></array>\n    ")
  endif()
  if(APP_FILES)
    list(TRANSFORM APP_FILES REPLACE "(.+)" "<string>\\1</string>" OUTPUT_VARIABLE strings)
    string(JOIN "" strings ${strings})
    string(APPEND APP_OPEN_KEYS "<key>CFBundleDocumentTypes</key>
    <array><dict>
        <key>CFBundleTypeRole</key><string>Editor</string>
        <key>LSHandlerRank</key><string>Alternate</string>
        <key>CFBundleTypeExtensions</key><array>${strings}</array>
    </dict></array>")
  endif()
  configure_file("${COMPOSI_APP_DIR}/Info.plist.in" "${folder}/Info.plist" @ONLY)
  set_target_properties(${target} PROPERTIES
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_INFO_PLIST "${folder}/Info.plist")
  set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${folder}/Info.plist")
  # The linker signs only the program. macOS shows no notification of an app without a signature for all its files.
  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND codesign --force --sign - "$<TARGET_BUNDLE_DIR:${target}>"
    VERBATIM)
endfunction()

function(composi_add_windows_app target folder)
  enable_language(RC)
  set(APP_ICON_LINE "")
  if(APP_ICON)
    set(icon "${folder}/app.ico")
    add_custom_command(OUTPUT "${icon}"
      COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File "${COMPOSI_APP_DIR}/make_ico.ps1" "${APP_ICON}" "${icon}"
      DEPENDS "${APP_ICON}" "${COMPOSI_APP_DIR}/make_ico.ps1"
      VERBATIM)
    set(APP_ICON_LINE "1 ICON \"app.ico\"") # the windows load the icon with this number
    set_source_files_properties("${folder}/app.rc" PROPERTIES OBJECT_DEPENDS "${icon}")
    add_custom_command(TARGET ${target} POST_BUILD # a notification reads it
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${APP_ICON}" "$<TARGET_FILE_DIR:${target}>/${APP_NAME}.png"
      VERBATIM)
  endif()
  string(REPLACE "." "," APP_VERSION_NUMBERS "${APP_VERSION}")
  configure_file("${COMPOSI_APP_DIR}/app.manifest.in" "${folder}/app.manifest" @ONLY)
  configure_file("${COMPOSI_APP_DIR}/app.rc.in" "${folder}/app.rc" @ONLY)
  target_sources(${target} PRIVATE "${folder}/app.rc" "${folder}/app.manifest") # CMake gives the manifest to the linker
  set_property(SOURCE "${folder}/app.rc" PROPERTY INCLUDE_DIRECTORIES "${folder}")
endfunction()
