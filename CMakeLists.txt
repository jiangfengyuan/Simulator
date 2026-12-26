cmake_minimum_required(VERSION 3.20)

# Configure the macOS slice before CMake selects and probes the compiler.
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
  set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "macOS target architecture")
  set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Candidate minimum, verify on target macOS")
endif()

project(Simulator VERSION 0.4.0 LANGUAGES C CXX)
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES STREQUAL "arm64")
  message(FATAL_ERROR "The macOS target requires -DCMAKE_OSX_ARCHITECTURES=arm64")
endif()
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(WIN32)
  add_compile_definitions(_WIN32_WINNT=0x0A00 WINVER=0x0A00)
endif()
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  add_compile_options(/utf-8 /W4)
elseif(MINGW)
  add_link_options("-Wl,--major-subsystem-version,10,--minor-subsystem-version,0")
endif()

add_library(sim_core STATIC src/sim.cpp src/save.cpp)
target_include_directories(sim_core PUBLIC src include)
add_executable(simulator src/main.cpp)
target_link_libraries(simulator PRIVATE sim_core)
include(cmake/SQLite.cmake)
add_library(world_core STATIC
  src/chronicle/policy.cpp src/chronicle/metrics.cpp src/chronicle/dossier.cpp
  src/world/units.cpp src/world/routes.cpp src/world/geography.cpp src/world/history.cpp
  src/world/books.cpp src/world/network.cpp src/world/demand.cpp
  src/world/operations.cpp src/world/management.cpp src/world/offers.cpp
  src/world/fulfilment.cpp src/world/finance.cpp src/world/actions.cpp src/world/corporate.cpp
  src/world/transition.cpp src/world/partnership.cpp
  src/world/calendar.cpp src/world/guidance.cpp src/world/codec.cpp src/world/validate.cpp
  src/world/session.cpp src/world/cli.cpp src/world/client.cpp)
target_include_directories(world_core PUBLIC src)
target_link_libraries(world_core PRIVATE sim_sqlite)
if(MSVC)
  target_compile_options(world_core PRIVATE /bigobj)
endif()
add_library(group_core STATIC src/group.cpp src/group_manager.cpp src/payables.cpp)
target_link_libraries(group_core PUBLIC sim_core)
add_library(group_session STATIC src/group_session.cpp src/group_store.cpp)
target_link_libraries(group_session PUBLIC group_core PRIVATE sim_sqlite)
set(world_docs world-guide.md world-sources.md mpd-references.md world-playtest.md)
list(TRANSFORM world_docs PREPEND "${PROJECT_SOURCE_DIR}/docs/")
include(cmake/Chronicle.cmake)
add_executable(simulator_group src/group_main.cpp)
stage_chronicle(simulator_group)
add_custom_command(TARGET simulator_group POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:simulator_group>/docs"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${world_docs} "$<TARGET_FILE_DIR:simulator_group>/docs"
  VERBATIM)
target_link_libraries(simulator_group PRIVATE group_session world_core)
include(cmake/BuildInfo.cmake)
include(CTest)
option(SIMULATOR_BUILD_GUI "Build the native SDL3 desktop game" OFF)
if(SIMULATOR_BUILD_GUI)
  if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/frontend/CMakeLists.txt")
    message(FATAL_ERROR "The SDL3 frontend is not present. Build without SIMULATOR_BUILD_GUI or add frontend/CMakeLists.txt.")
  endif()
  add_subdirectory(frontend)
endif()
if(WIN32)
  add_executable(dx12_probe src/dx12_probe.cpp)
  target_link_libraries(dx12_probe PRIVATE d3d12 dxgi)
  install(TARGETS dx12_probe RUNTIME DESTINATION bin)
endif()

if(BUILD_TESTING)
  add_executable(chronicle_test tests/chronicle_test.cpp)
  target_link_libraries(chronicle_test PRIVATE world_core sim_sqlite)
  add_test(NAME chronicle_test COMMAND "${CMAKE_COMMAND}"
    "-DPROGRAM=$<TARGET_FILE:chronicle_test>" "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/chronicle-tests"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/isolated_test.cmake")
  set_tests_properties(chronicle_test PROPERTIES TIMEOUT 120)
  add_executable(world_test tests/world_test.cpp)
  add_executable(world_play_test tests/world_play_test.cpp)
  target_link_libraries(world_play_test PRIVATE world_core)
  add_test(NAME world_play_test COMMAND world_play_test)
  add_executable(world_strategy_test tests/world_strategy_test.cpp)
  target_link_libraries(world_strategy_test PRIVATE world_core)
  add_test(NAME world_strategy_test COMMAND world_strategy_test)
  set_tests_properties(world_strategy_test PROPERTIES TIMEOUT 180)
  add_executable(world_economy_test tests/world_economy_test.cpp)
  add_executable(world_grid_test tests/world_grid_test.cpp)
  add_executable(world_campaign_test tests/world_campaign_test.cpp)
  target_link_libraries(world_campaign_test PRIVATE world_core)
  add_test(NAME world_campaign_test COMMAND world_campaign_test)
  set_tests_properties(world_campaign_test PROPERTIES TIMEOUT 180)
  target_link_libraries(world_grid_test PRIVATE world_core)
  add_test(NAME world_grid_test COMMAND world_grid_test)
  set_tests_properties(world_grid_test PROPERTIES TIMEOUT 180)
  target_link_libraries(world_economy_test PRIVATE world_core)
  add_test(NAME world_economy_test COMMAND world_economy_test)
  set_tests_properties(world_economy_test PROPERTIES TIMEOUT 120)
  target_link_libraries(world_test PRIVATE world_core sim_sqlite)
  add_test(NAME world_test COMMAND "${CMAKE_COMMAND}"
    "-DPROGRAM=$<TARGET_FILE:world_test>" "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/world-tests"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/isolated_test.cmake")
  foreach(test_name IN ITEMS sim_test save_test)
    add_executable(${test_name} tests/${test_name}.cpp)
    target_link_libraries(${test_name} PRIVATE sim_core)
    add_test(NAME ${test_name} COMMAND ${test_name})
  endforeach()
  add_test(NAME cli_campaign COMMAND "${CMAKE_COMMAND}"
    "-DPROGRAM=$<TARGET_FILE:simulator>" "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/cli-tests"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_campaign.cmake")
  foreach(test_name IN ITEMS group_test group_manager_test payables_test group_store_test group_session_test)
    add_executable(${test_name} tests/${test_name}.cpp)
    target_link_libraries(${test_name} PRIVATE group_session sim_sqlite)
    add_test(NAME ${test_name} COMMAND ${test_name})
  endforeach()
  add_test(NAME group_campaign COMMAND "${CMAKE_COMMAND}"
    "-DCLASSIC=$<TARGET_FILE:simulator>"
    "-DPROGRAM=$<TARGET_FILE:simulator_group>" "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/group-cli-tests"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/group_campaign.cmake")
  add_executable(storage_safety_test tests/storage_safety_test.cpp)
  target_link_libraries(storage_safety_test PRIVATE group_session sim_sqlite)
  add_test(NAME storage_safety COMMAND "${CMAKE_COMMAND}"
    "-DPROGRAM=$<TARGET_FILE:storage_safety_test>" "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/safety-tests"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/isolated_test.cmake")
  find_package(Python3 3.9 QUIET COMPONENTS Interpreter)
  if(Python3_Interpreter_FOUND)
    set(build_info_clients "$<TARGET_FILE:simulator>" "$<TARGET_FILE:simulator_group>")
    if(TARGET simulator_gui)
      list(APPEND build_info_clients "$<TARGET_FILE:simulator_gui>")
    endif()
    add_test(NAME native_build_info COMMAND "${Python3_EXECUTABLE}" -B -X utf8
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_build_info.py" "${PROJECT_VERSION}" "${_revision}" ${build_info_clients})
    add_test(NAME chronicle_archive COMMAND "${Python3_EXECUTABLE}" -B -X utf8
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/chronicle.py" --check)
    set_tests_properties(chronicle_archive PROPERTIES TIMEOUT 180)
    add_test(NAME chronicle_cli COMMAND "${Python3_EXECUTABLE}" -B -X utf8
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_chronicle.py" "$<TARGET_FILE:simulator_group>")
    set_tests_properties(chronicle_cli PROPERTIES TIMEOUT 120)
    add_test(NAME first_week_22 COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/first_week.py" "$<TARGET_FILE:simulator_group>")
    add_test(NAME save_exchange COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_exchange.py" "$<TARGET_FILE:simulator_group>")
    add_test(NAME save_backup COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_backup.py" "$<TARGET_FILE:simulator>" "$<TARGET_FILE:simulator_group>")
  else()
    message(WARNING "Install Python 3.9+ for the full first-week, save exchange and backup tests.")
  endif()
endif()
install(TARGETS simulator simulator_group RUNTIME DESTINATION bin)
install(FILES ${world_docs} DESTINATION bin/docs)
if(MSVC)
  get_property(_local_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
  foreach(_target IN LISTS _local_targets)
    get_target_property(_type ${_target} TYPE)
    if(_type STREQUAL "EXECUTABLE")
      target_link_options(${_target} PRIVATE /SUBSYSTEM:CONSOLE,10.00)
    endif()
  endforeach()
endif()
