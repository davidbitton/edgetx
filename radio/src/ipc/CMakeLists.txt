if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  cmake_minimum_required(VERSION 3.21)
  project(ventuno-ipc LANGUAGES C CXX)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_C_STANDARD 11)
  enable_testing()
endif()

add_library(ventuno_ipc STATIC
  ventuno_ipc.c
  ventuno_ipc_link.c
  ventuno_ipc_bridge.c
)
target_include_directories(ventuno_ipc PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(ventuno-ipc-tests
  tests/ventuno_ipc_test.cpp
)
target_link_libraries(ventuno-ipc-tests PRIVATE ventuno_ipc)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(ventuno_ipc PRIVATE -Wall -Wextra)
  target_compile_options(ventuno-ipc-tests PRIVATE -Wall -Wextra)
endif()

add_custom_target(tests-ventuno-ipc
  COMMAND $<TARGET_FILE:ventuno-ipc-tests>
  DEPENDS ventuno-ipc-tests
)

add_test(NAME ventuno-ipc COMMAND ventuno-ipc-tests)
