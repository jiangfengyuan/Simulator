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
endif()
file(GLOB _core CONFIGURE_DEPENDS RELATIVE "${PROJECT_SOURCE_DIR}" "src/*.cpp" "src/*.hpp")
set(_input "")
foreach(_name IN LISTS _core)
  file(READ "${PROJECT_SOURCE_DIR}/${_name}" _text)
  string(REPLACE "\r\n" "\n" _text "${_text}")
  string(SHA256 _sha "${_text}")
  string(APPEND _input "${_name}:${_sha}\n")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/${_name}")
endforeach()
foreach(_name third_party/sqlite/sqlite3.c third_party/sqlite/sqlite3.h)
  file(SHA256 "${PROJECT_SOURCE_DIR}/${_name}" _sha)
  string(APPEND _input "${_name}:${_sha}\n")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/${_name}")
endforeach()
string(SHA256 _hash "${_input}")
target_compile_definitions(simulator_group PRIVATE SIMULATOR_VERSION="${PROJECT_VERSION}"
  SIMULATOR_COMMIT="${_revision}" SIMULATOR_CORE_HASH="${_hash}" SIMULATOR_PLATFORM="${CMAKE_SYSTEM_NAME}")
