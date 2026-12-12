set(SIMULATOR_SDL3_ROOT "${CMAKE_SOURCE_DIR}/third_party/SDL3-3.2.16/cmake" CACHE PATH "SDL3 3.2.16 CMake package directory")
set(SIMULATOR_SDL3_TTF_ROOT "${CMAKE_SOURCE_DIR}/third_party/SDL3_ttf-3.2.2/cmake" CACHE PATH "SDL3_ttf 3.2.2 CMake package directory")

find_package(SDL3 3.2.16 EXACT REQUIRED CONFIG PATHS "${SIMULATOR_SDL3_ROOT}" NO_DEFAULT_PATH)
find_package(SDL3_ttf 3.2.2 EXACT REQUIRED CONFIG PATHS "${SIMULATOR_SDL3_TTF_ROOT}" NO_DEFAULT_PATH)

file(GLOB art_sources "${CMAKE_CURRENT_SOURCE_DIR}/assets/source/*.svg")
foreach(source IN LISTS art_sources)
    get_filename_component(stem "${source}" NAME_WE)
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/${stem}.bmp")
        message(FATAL_ERROR "Missing ${stem}.bmp. Run python frontend/tools/make_art.py --runtime-only from the project root.")
    endif()
endforeach()
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/NotoSansCJKsc-Regular.otf")
    message(FATAL_ERROR "Missing NotoSansCJKsc-Regular.otf. See docs/packaging.md for the font and SHA-256.")
endif()

add_executable(simulator_gui
    main.cpp
    app.cpp
    acceptance.cpp
    game.cpp
    pages.cpp
    renderer.cpp
)
target_link_libraries(simulator_gui PRIVATE group_session sim_sqlite SDL3::SDL3 SDL3_ttf::SDL3_ttf)
target_include_directories(simulator_gui PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
if(MSVC)
    target_link_options(simulator_gui PRIVATE /SUBSYSTEM:CONSOLE,10.00)
endif()
target_compile_definitions(simulator_gui PRIVATE SIMULATOR_VERSION="${PROJECT_VERSION}")

if(BUILD_TESTING)
    add_executable(gui_session_test ../tests/gui_session_test.cpp game.cpp)
    target_include_directories(gui_session_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(gui_session_test PRIVATE group_session sim_sqlite)
    add_test(NAME gui_session_test COMMAND gui_session_test)
endif()

add_custom_command(TARGET simulator_gui POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:simulator_gui>/assets"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:SDL3::SDL3>" "$<TARGET_FILE_DIR:simulator_gui>/$<TARGET_FILE_NAME:SDL3::SDL3>"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:SDL3_ttf::SDL3_ttf>" "$<TARGET_FILE_DIR:simulator_gui>/$<TARGET_FILE_NAME:SDL3_ttf::SDL3_ttf>"
)

install(TARGETS simulator_gui RUNTIME DESTINATION bin)
if(WIN32)
    install(FILES "$<TARGET_FILE:SDL3::SDL3>" "$<TARGET_FILE:SDL3_ttf::SDL3_ttf>" DESTINATION bin)
endif()
install(DIRECTORY assets/ DESTINATION bin/assets)
