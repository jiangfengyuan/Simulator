if(APPLE)
    include("${PROJECT_SOURCE_DIR}/cmake/MacFrameworks.cmake")
else()
    set(SIMULATOR_SDL3_ROOT "${CMAKE_SOURCE_DIR}/third_party/SDL3-3.2.16/cmake" CACHE PATH "SDL3 3.2.16 CMake package directory")
    set(SIMULATOR_SDL3_TTF_ROOT "${CMAKE_SOURCE_DIR}/third_party/SDL3_ttf-3.2.2/cmake" CACHE PATH "SDL3_ttf 3.2.2 CMake package directory")
    find_package(SDL3 3.2.16 EXACT REQUIRED CONFIG PATHS "${SIMULATOR_SDL3_ROOT}" NO_DEFAULT_PATH)
    find_package(SDL3_ttf 3.2.2 EXACT REQUIRED CONFIG PATHS "${SIMULATOR_SDL3_TTF_ROOT}" NO_DEFAULT_PATH)
endif()

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/NotoSansCJKsc-Regular.otf")
    message(FATAL_ERROR "Missing NotoSansCJKsc-Regular.otf. See docs/packaging.md for the font and SHA-256.")
endif()

add_executable(simulator_gui
    main.cpp
    options.cpp
    app.cpp
    journal.cpp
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
target_link_libraries(simulator_gui PRIVATE group_session sim_sqlite SDL3::SDL3 SDL3_ttf::SDL3_ttf mimi_graphics)
target_include_directories(simulator_gui PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
if(MSVC)
    target_link_options(simulator_gui PRIVATE /SUBSYSTEM:WINDOWS,10.00 /ENTRY:wmainCRTStartup)
endif()
set(simulator_identifier "com.jiangfengyuan.Simulator")
target_compile_definitions(simulator_gui PRIVATE SIMULATOR_VERSION="${PROJECT_VERSION}"
    SIMULATOR_IDENTIFIER="${simulator_identifier}")

if(BUILD_TESTING)
    add_executable(gui_session_test ../tests/gui_session_test.cpp game.cpp options.cpp)
    target_include_directories(gui_session_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(gui_session_test PRIVATE group_session sim_sqlite)
    add_test(NAME gui_session_test COMMAND "${CMAKE_COMMAND}"
      "-DPROGRAM=$<TARGET_FILE:gui_session_test>" "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/gui-tests"
      -P "${PROJECT_SOURCE_DIR}/tests/isolated_test.cmake")
endif()

if(APPLE)
    target_sources(simulator_gui PRIVATE benchmark.cpp)
    include("${PROJECT_SOURCE_DIR}/cmake/MacBundle.cmake")
    return()
endif()

set(game_assets assets/NotoSansCJKsc-Regular.otf assets/NotoSansSC-OFL.txt
                assets/SDL3-LICENSE.txt assets/SDL3_ttf-LICENSE.txt)
list(TRANSFORM game_assets PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
add_custom_command(TARGET simulator_gui POST_BUILD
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
