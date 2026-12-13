cmake_minimum_required(VERSION 3.28)
project(setpulse VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  add_compile_options(/W4 /permissive- /WX)
else()
  add_compile_options(-Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror)
endif()

enable_testing()

if(SETPULSE_SANITIZERS)
  if(MSVC)
    add_compile_options(/fsanitize=address)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    add_compile_options(-fsanitize=address,undefined)
    add_link_options(-fsanitize=address,undefined)
  else()
    add_compile_options(-fsanitize=address,undefined)
    add_link_options(-fsanitize=address,undefined)
  endif()
endif()

if(SETPULSE_TSAN)
  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    message(FATAL_ERROR "TSan requires Clang or GCC")
  endif()
  add_compile_options(-fsanitize=thread)
  add_link_options(-fsanitize=thread)
endif()

add_library(setpulse_core STATIC
  src/journal.cpp
  src/replay.cpp
  src/market.cpp
)
target_include_directories(setpulse_core PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)

add_executable(setpulse_tests
  tests/unit/test_main.cpp
  tests/unit/ring_buffer_test.cpp
  tests/unit/event_test.cpp
  tests/unit/synthetic_test.cpp
  tests/unit/sequence_test.cpp
  tests/unit/journal_test.cpp
  tests/unit/replay_test.cpp
  tests/unit/market_test.cpp
  tests/property/replay_property_test.cpp
  tests/concurrency/ring_concurrency_test.cpp
)
target_link_libraries(setpulse_tests PRIVATE setpulse_core)
add_test(NAME setpulse_tests COMMAND setpulse_tests)
if(SETPULSE_SANITIZERS AND WIN32 AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  string(REGEX MATCH "^[0-9]+" LLVM_VERSION_MAJOR "${CMAKE_CXX_COMPILER_VERSION}")
  get_filename_component(LLVM_BIN_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
  get_filename_component(LLVM_ROOT_DIR "${LLVM_BIN_DIR}" DIRECTORY)
  set(LLVM_ASAN_RUNTIME_DIR
      "${LLVM_ROOT_DIR}/lib/clang/${LLVM_VERSION_MAJOR}/lib/windows")
  if(EXISTS "${LLVM_ASAN_RUNTIME_DIR}/clang_rt.asan_dynamic-x86_64.dll")
    set_property(TEST setpulse_tests APPEND PROPERTY ENVIRONMENT_MODIFICATION
      "PATH=path_list_prepend:${LLVM_ASAN_RUNTIME_DIR}")
  endif()
endif()

add_executable(setpulse-ingest apps/ingest/main.cpp)
target_link_libraries(setpulse-ingest PRIVATE setpulse_core)

add_executable(setpulse-replay apps/replay/main.cpp)
target_link_libraries(setpulse-replay PRIVATE setpulse_core)

add_executable(setpulse-inspect apps/inspect/main.cpp)
target_link_libraries(setpulse-inspect PRIVATE setpulse_core)

add_executable(setpulse-mpmc-benchmark benchmarks/mpmc.cpp)
target_link_libraries(setpulse-mpmc-benchmark PRIVATE setpulse_core)

find_package(Threads REQUIRED)
add_executable(setpulse-pipeline-benchmark benchmarks/pipeline.cpp)
target_link_libraries(setpulse-pipeline-benchmark PRIVATE setpulse_core Threads::Threads)
