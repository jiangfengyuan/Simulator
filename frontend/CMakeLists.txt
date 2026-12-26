if(APPLE)
    include("${PROJECT_SOURCE_DIR}/cmake/MacFrameworks.cmake")
else()
    set(SIMULATOR_SDL3_ROOT "${CMAKE_SOURCE_DIR}/third_party/SDL3-3.2.16/cmake" CACHE PATH "SDL3 3.2.16 CMake package directory")
    set(SIMULATOR_SDL3_TTF_ROOT "${CMAKE_SOURCE_DIR}/third_party/SDL3_ttf-3.2.2/cmake" CACHE PATH "SDL3_ttf 3.2.2 CMake package directory")
    find_package(SDL3 3.2.16 EXACT REQUIRED CONFIG PATHS "${SIMULATOR_SDL3_ROOT}" NO_DEFAULT_PATH)
    find_package(SDL3_ttf 3.2.2 EXACT REQUIRED CONFIG PATHS "${SIMULATOR_SDL3_TTF_ROOT}" NO_DEFAULT_PATH)
endif()

# One allowlist for Windows installs, the signed Mac bundle and offline packages.
set(font_manifest "${CMAKE_CURRENT_SOURCE_DIR}/fonts.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${font_manifest}")
file(READ "${font_manifest}" font_catalog)
string(JSON font_count LENGTH "${font_catalog}")
math(EXPR last_font "${font_count} - 1")
set(game_assets assets/SDL3-LICENSE.txt assets/SDL3_ttf-LICENSE.txt)
foreach(i RANGE ${last_font})
    string(JSON name MEMBER "${font_catalog}" ${i})
    string(JSON expected GET "${font_catalog}" "${name}" sha256)
    set(asset "${CMAKE_CURRENT_SOURCE_DIR}/assets/${name}")
    if(NOT EXISTS "${asset}" OR IS_SYMLINK "${asset}")
        message(FATAL_ERROR "Missing ${name}. Run python scripts/prepare-macos.py --assets-only (all platforms).")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${asset}")
    file(SHA256 "${asset}" actual)
    if(NOT actual STREQUAL expected)
        message(FATAL_ERROR "Unexpected SHA-256 for ${name}. See docs/packaging.md.")
    endif()
    list(APPEND game_assets "assets/${name}")
endforeach()

add_executable(simulator_gui
    business/desk.cpp
    business/panels.cpp
    business/atlas.cpp
    business/chronicle.cpp
    business/operations.cpp
    business/books.cpp
    business/scene.cpp
    business/cityscape.cpp
    business/check.cpp
    main.cpp
    options.cpp
    app.cpp
    journal.cpp
    finder.cpp
    display.cpp
    graphics_check.cpp
    graphics_lab.cpp
    acceptance.cpp
    game.cpp
    files.cpp
    pages.cpp
    renderer.cpp
    icons.cpp
    scenery.cpp
    workplace.cpp
    locations.cpp
    places.cpp
    isometric.cpp
    campus.cpp
    city.cpp
    interiors.cpp
    world.cpp
    industries.cpp
    ui.cpp
    harbor.cpp
    office.cpp
    orders.cpp
    records.cpp
    dialogs.cpp
)
set_target_properties(simulator_gui PROPERTIES OUTPUT_NAME MimiEnterprise)
if(WIN32)
    find_program(MIMI_PWSH NAMES pwsh.exe powershell.exe REQUIRED)
    set(icon "${CMAKE_CURRENT_BINARY_DIR}/MimiEnterprise.ico")
    add_custom_command(OUTPUT "${icon}"
        COMMAND "${MIMI_PWSH}" -NoProfile -File "${CMAKE_CURRENT_SOURCE_DIR}/tools/icon.ps1" "${icon}"
        DEPENDS tools/icon.ps1 macos/Simulator.svg VERBATIM)
    configure_file(brand.rc.in MimiEnterprise.rc @ONLY)
    target_sources(simulator_gui PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/MimiEnterprise.rc" "${icon}")
endif()
include(graphics/graphics.cmake)
target_link_libraries(simulator_gui PRIVATE group_session world_core sim_sqlite sim_build_info SDL3::SDL3 SDL3_ttf::SDL3_ttf mimi_graphics)
target_include_directories(simulator_gui PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
if(MSVC)
    target_link_options(simulator_gui PRIVATE /SUBSYSTEM:WINDOWS,10.00 /ENTRY:wmainCRTStartup)
endif()
set(simulator_identifier "com.jiangfengyuan.Simulator")
target_compile_definitions(simulator_gui PRIVATE SIMULATOR_VERSION="${PROJECT_VERSION}"
    SIMULATOR_IDENTIFIER="${simulator_identifier}")

if(BUILD_TESTING)
    find_package(Python3 3.9 QUIET COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        add_test(NAME gui_font_assets COMMAND "${Python3_EXECUTABLE}"
            "${PROJECT_SOURCE_DIR}/tests/font_assets.py")
    endif()
    if(WIN32 OR APPLE)
        add_test(NAME world_desktop_headless COMMAND "${CMAKE_COMMAND}"
            "-DPROGRAM=$<TARGET_FILE:simulator_gui>" "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/world-ui-tests"
            -P "${PROJECT_SOURCE_DIR}/tests/world_desktop.cmake")
    endif()
    add_executable(gui_session_test ../tests/gui_session_test.cpp game.cpp options.cpp)
    target_include_directories(gui_session_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(gui_session_test PRIVATE group_session sim_sqlite)
    add_test(NAME gui_session_test COMMAND "${CMAKE_COMMAND}"
      "-DPROGRAM=$<TARGET_FILE:gui_session_test>" "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/gui-tests"
      -P "${PROJECT_SOURCE_DIR}/tests/isolated_test.cmake")
endif()

if(APPLE)
    enable_language(OBJCXX)
    target_sources(simulator_gui PRIVATE benchmark.cpp macos/desktop.mm macos/check.mm)
    set_source_files_properties(macos/desktop.mm macos/check.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    set_target_properties(simulator_gui PROPERTIES OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED YES)
    target_link_libraries(simulator_gui PRIVATE "-framework AppKit")
    include("${PROJECT_SOURCE_DIR}/cmake/MacBundle.cmake")
    return()
endif()

stage_chronicle(simulator_gui)
list(TRANSFORM game_assets PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
set_property(TARGET simulator_gui APPEND PROPERTY LINK_DEPENDS ${game_assets})
add_custom_command(TARGET simulator_gui POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:simulator_gui>/docs"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${world_docs} "$<TARGET_FILE_DIR:simulator_gui>/docs"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:simulator_gui>/assets"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${game_assets} "$<TARGET_FILE_DIR:simulator_gui>/assets"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:SDL3::SDL3>" "$<TARGET_FILE_DIR:simulator_gui>/$<TARGET_FILE_NAME:SDL3::SDL3>"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:SDL3_ttf::SDL3_ttf>" "$<TARGET_FILE_DIR:simulator_gui>/$<TARGET_FILE_NAME:SDL3_ttf::SDL3_ttf>"
)

install(TARGETS simulator_gui RUNTIME DESTINATION bin)
if(WIN32)
    install(FILES "$<TARGET_FILE:SDL3::SDL3>" "$<TARGET_FILE:SDL3_ttf::SDL3_ttf>" DESTINATION bin)
endif()
install(FILES ${game_assets} DESTINATION bin/assets)
