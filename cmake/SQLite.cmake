# The database used by all four targets is built from the same upstream source.
# No system SQLite version, binary download or shell is needed.
enable_language(C)
set(_sqlite_dir "${CMAKE_CURRENT_LIST_DIR}/../third_party/sqlite")
add_library(sim_sqlite STATIC "${_sqlite_dir}/sqlite3.c")
target_include_directories(sim_sqlite PUBLIC "${_sqlite_dir}")
target_compile_definitions(sim_sqlite PRIVATE SQLITE_OMIT_LOAD_EXTENSION=1 SQLITE_DQS=0
  SQLITE_DEFAULT_FOREIGN_KEYS=1 SQLITE_TRUSTED_SCHEMA=0 SQLITE_THREADSAFE=1)
if(UNIX)
  find_package(Threads REQUIRED)
  target_link_libraries(sim_sqlite PUBLIC Threads::Threads)
endif()
