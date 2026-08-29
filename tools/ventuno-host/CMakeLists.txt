if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  cmake_minimum_required(VERSION 3.21)
  project(ventuno-host LANGUAGES C CXX)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_C_STANDARD 11)
  enable_testing()
  add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../radio/src/ipc ventuno_ipc)
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  add_executable(ventuno-host ventuno_host.cpp)
else()
  add_executable(ventuno-host EXCLUDE_FROM_ALL ventuno_host.cpp)
endif()
target_link_libraries(ventuno-host PRIVATE ventuno_ipc)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(ventuno-host PRIVATE -Wall -Wextra)
endif()

if(APPLE)
  # posix_openpt / ptsname on Darwin
  target_compile_definitions(ventuno-host PRIVATE _DARWIN_C_SOURCE)
endif()

add_test(NAME ventuno-host-self-test COMMAND ventuno-host --self-test)
