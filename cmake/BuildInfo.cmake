# Embed the revision and a line-ending independent hash of the operating core.
# Do not accidentally attribute an unpacked source archive to a parent checkout.
set(_revision "archive")
if(EXISTS "${PROJECT_SOURCE_DIR}/.git")
  find_package(Git QUIET)
  if(Git_FOUND)
    execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse --verify HEAD
      WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}" OUTPUT_VARIABLE _head
      OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(_head MATCHES "^[a-f0-9]+$")
      set(_revision "${_head}")
    endif()
    execute_process(COMMAND "${GIT_EXECUTABLE}" symbolic-ref -q HEAD
      WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}" OUTPUT_VARIABLE _ref
      OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    foreach(_name HEAD "${_ref}")
      if(_name AND EXISTS "${PROJECT_SOURCE_DIR}/.git/${_name}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/.git/${_name}")
      endif()
    endforeach()
  endif()
elseif(EXISTS "${PROJECT_SOURCE_DIR}/SOURCE_REVISION.txt")
  # The source fingerprint below is independently recomputed on each host.
  set(_stamp "${PROJECT_SOURCE_DIR}/SOURCE_REVISION.txt")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_stamp}")
  file(READ "${_stamp}" _head)
  string(STRIP "${_head}" _head)
  string(LENGTH "${_head}" _length)
  if(NOT _head MATCHES "^[a-f0-9]+$" OR NOT (_length EQUAL 40 OR _length EQUAL 64))
    message(FATAL_ERROR "Invalid SOURCE_REVISION.txt in the source archive")
  endif()
  set(_revision "${_head}")
endif()
file(GLOB _core CONFIGURE_DEPENDS RELATIVE "${PROJECT_SOURCE_DIR}" "src/*.cpp" "src/*.hpp"
     "src/world/*.cpp" "src/world/*.hpp" "src/world/*.inc"
     "src/chronicle/*.cpp" "src/chronicle/*.hpp" "src/chronicle/*.inc")
# Hash the same desktop sources on both hosts, including both renderers. Only
# source inputs belong here, never a local SDK, installed fonts or build output.
file(GLOB _desktop CONFIGURE_DEPENDS RELATIVE "${PROJECT_SOURCE_DIR}"
     "CMakeLists.txt" "CMakePresets.json" "cmake/*.cmake" "frontend/CMakeLists.txt"
     "frontend/*.cpp" "frontend/*.hpp" "frontend/fonts.json" "frontend/*.rc.in"
     "frontend/business/*.cpp" "frontend/business/*.hpp" "frontend/business/*.inc"
     "frontend/graphics/*.cpp" "frontend/graphics/*.hpp" "frontend/graphics/*.mm"
     "frontend/graphics/*.metal" "frontend/graphics/*.hlsl" "frontend/graphics/*.h"
     "frontend/graphics/*.cmake" "frontend/graphics/*.h.in" "frontend/tools/icon.ps1"
     "frontend/macos/*.swift" "frontend/macos/*.svg" "frontend/macos/*.plist.in"
     "frontend/macos/*.mm" "frontend/macos/*.hpp")
function(simulator_fingerprint out)
  set(_input "")
  foreach(_name IN LISTS ARGN)
    set(_file "${PROJECT_SOURCE_DIR}/${_name}")
    if(_name MATCHES "^third_party/")
      file(SHA256 "${_file}" _sha)
    else()
      file(READ "${_file}" _text)
      string(REPLACE "\r\n" "\n" _text "${_text}")
      string(SHA256 _sha "${_text}")
    endif()
    string(APPEND _input "${_name}:${_sha}\n")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_file}")
  endforeach()
  string(SHA256 _hash "${_input}")
  set("${out}" "${_hash}" PARENT_SCOPE)
endfunction()
simulator_fingerprint(_core_hash ${_core} third_party/sqlite/sqlite3.c third_party/sqlite/sqlite3.h)
simulator_fingerprint(_desktop_hash ${_desktop})

# Rebuilding the small identity object avoids recompiling the whole GUI on a commit.
add_library(sim_build_info STATIC src/build_info.cpp)
target_include_directories(sim_build_info PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_compile_definitions(sim_build_info PRIVATE SIMULATOR_VERSION="${PROJECT_VERSION}"
  SIMULATOR_COMMIT="${_revision}" SIMULATOR_CORE_HASH="${_core_hash}"
  SIMULATOR_DESKTOP_HASH="${_desktop_hash}" SIMULATOR_PLATFORM="${CMAKE_SYSTEM_NAME}")
target_link_libraries(simulator_group PRIVATE sim_build_info)
target_link_libraries(simulator PRIVATE sim_build_info)
