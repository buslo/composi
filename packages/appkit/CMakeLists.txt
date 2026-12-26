composi_add_package(appkit DEPS composi::ui "-framework AppKit" "-framework Carbon" "-framework CoreText" "-framework QuartzCore" "-framework UniformTypeIdentifiers" "-framework UserNotifications")
if(BUILD_TESTING)
  target_link_libraries(composi_appkit_tests PRIVATE composi::query) # a Mutation as the `on_save` of a Draft
endif()
