set_target_properties(simulator_gui PROPERTIES
    MACOSX_BUNDLE TRUE OUTPUT_NAME MimiEnterprise
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/macos/Info.plist.in"
    MACOSX_BUNDLE_GUI_IDENTIFIER "${simulator_identifier}"
    MACOSX_BUNDLE_BUNDLE_NAME MimiEnterprise
    MACOSX_BUNDLE_ICON_FILE MimiEnterprise.icns
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    BUILD_WITH_INSTALL_RPATH TRUE INSTALL_RPATH "@executable_path/../Frameworks"
    INSTALL_RPATH_USE_LINK_PATH FALSE)
target_link_options(simulator_gui PRIVATE "-Wl,-headerpad_max_install_names")

set(icon "${CMAKE_CURRENT_BINARY_DIR}/MimiEnterprise.icns")
set(iconset "${CMAKE_CURRENT_BINARY_DIR}/MimiEnterprise.iconset")
add_custom_command(OUTPUT "${icon}"
    COMMAND xcrun swift -module-cache-path "${CMAKE_CURRENT_BINARY_DIR}/swift-cache"
        "${CMAKE_CURRENT_SOURCE_DIR}/macos/MakeIcon.swift" "${CMAKE_CURRENT_SOURCE_DIR}/macos/Simulator.svg" "${iconset}"
    COMMAND iconutil --convert icns "${iconset}" --output "${icon}"
    DEPENDS macos/MakeIcon.swift macos/Simulator.svg VERBATIM)
set_source_files_properties("${icon}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
set(assets ${game_assets})
set_source_files_properties(${assets} PROPERTIES MACOSX_PACKAGE_LOCATION Resources/assets)
file(GLOB notices CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/*.txt")
set_source_files_properties(${notices} PROPERTIES MACOSX_PACKAGE_LOCATION Resources/assets/licenses)
set_property(TARGET simulator_gui APPEND PROPERTY LINK_DEPENDS ${notices})
target_sources(simulator_gui PRIVATE ${notices})
set_source_files_properties(${world_docs} PROPERTIES MACOSX_PACKAGE_LOCATION Resources/docs)
set_property(TARGET simulator_gui APPEND PROPERTY LINK_DEPENDS ${world_docs})
target_sources(simulator_gui PRIVATE "${icon}" ${assets} ${world_docs})
foreach(item IN LISTS chronicle_files)
  get_filename_component(folder "${item}" DIRECTORY)
  set_source_files_properties("${PROJECT_SOURCE_DIR}/${item}" PROPERTIES MACOSX_PACKAGE_LOCATION "Resources/${folder}")
endforeach()
set_property(TARGET simulator_gui APPEND PROPERTY LINK_DEPENDS ${chronicle_absolute})
target_sources(simulator_gui PRIVATE ${chronicle_absolute})
set(pack "${PROJECT_SOURCE_DIR}/scripts/package-macos.py")
set(check "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_assets.py")
set_property(TARGET simulator_gui APPEND PROPERTY LINK_DEPENDS
    "${pack}" "${check}" "${CMAKE_CURRENT_SOURCE_DIR}/macos/Info.plist.in" "${icon}")
foreach(asset IN LISTS assets)
    set_property(TARGET simulator_gui APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${asset}")
endforeach()
add_custom_command(TARGET simulator_gui POST_BUILD
    COMMAND "${Python3_EXECUTABLE}" "${check}"
    COMMAND "${Python3_EXECUTABLE}" "${pack}" embed "$<TARGET_BUNDLE_DIR:simulator_gui>"
        "${SIMULATOR_SDL3_ROOT}" "${SIMULATOR_SDL3_TTF_ROOT}"
    COMMENT "Embed, sign locally and verify the arm64 application" VERBATIM)
if(BUILD_TESTING)
    add_test(NAME macos_bundle COMMAND "${Python3_EXECUTABLE}" "${pack}" verify "$<TARGET_BUNDLE_DIR:simulator_gui>")
    add_test(NAME macos_packaging_safety COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/macos_package.py" "$<TARGET_BUNDLE_DIR:simulator_gui>")
    add_test(NAME gui_assets COMMAND "${Python3_EXECUTABLE}" "${check}" --macos --runtime "$<TARGET_BUNDLE_DIR:simulator_gui>/Contents/Resources/assets")
endif()
install(TARGETS simulator_gui BUNDLE DESTINATION .)
