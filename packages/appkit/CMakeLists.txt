composi_add_package(appkit DEPS composi::ui "-framework AppKit" "-framework CoreText" "-framework QuartzCore" "-framework UniformTypeIdentifiers")
if(BUILD_TESTING)
  target_link_libraries(composi_appkit_tests PRIVATE composi::query) # a Mutation as the `on_save` of a Draft
endif()
