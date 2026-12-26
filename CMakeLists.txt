cmake_minimum_required(VERSION 3.16)
project(orderbook LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)      # benchmark numbers from Debug builds are meaningless
endif()

option(OB_SANITIZE "Build with AddressSanitizer + UndefinedBehaviorSanitizer" OFF)
add_compile_options(-Wall -Wextra)
if(OB_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -g)
  add_link_options(-fsanitize=address,undefined)
endif()

# --- the engine as a library: add new .cpp files to this list as you create them ---
add_library(ob_lib
  src/order_book.cpp
  src/reference_book.cpp
)
target_include_directories(ob_lib PUBLIC include)

# --- interactive runner ---
add_executable(runner tools/runner.cpp)
target_link_libraries(runner PRIVATE ob_lib)

# --- tests (GoogleTest is downloaded automatically the first time you configure) ---
include(FetchContent)
FetchContent_Declare(googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG        v1.15.2)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

enable_testing()
add_executable(tests_basic tests/test_basic.cpp)
target_link_libraries(tests_basic PRIVATE ob_lib GTest::gtest_main)
add_test(NAME basic COMMAND tests_basic)

add_executable(tests_reference tests/test_reference.cpp)
target_link_libraries(tests_reference PRIVATE ob_lib GTest::gtest_main)
add_test(NAME reference COMMAND tests_reference)

add_executable(tests_fuzz tests/test_fuzz.cpp)
target_link_libraries(tests_fuzz PRIVATE ob_lib GTest::gtest_main)
add_test(NAME fuzz COMMAND tests_fuzz)

# --- Week 3: picked up automatically once you create these files ---
if(EXISTS ${CMAKE_SOURCE_DIR}/src/fast_order_book.cpp AND EXISTS ${CMAKE_SOURCE_DIR}/include/ob/fast_order_book.hpp)
  target_sources(ob_lib PRIVATE src/fast_order_book.cpp)
  target_compile_definitions(ob_lib PUBLIC OB_HAVE_FAST)
  add_executable(tests_fast tests/test_fast.cpp)
  target_link_libraries(tests_fast PRIVATE ob_lib GTest::gtest_main)
  add_test(NAME fast COMMAND tests_fast)
endif()

# --- benchmarks ---
add_executable(bench_latency bench/bench_latency.cpp)
target_link_libraries(bench_latency PRIVATE ob_lib)

# Google Benchmark (optional). Enable with:  cmake -S . -B build -DOB_GBENCH=ON
option(OB_GBENCH "Build the Google Benchmark target" OFF)
if(OB_GBENCH)
  set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
  set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(benchmark
    GIT_REPOSITORY https://github.com/google/benchmark.git
    GIT_TAG        v1.9.1)
  FetchContent_MakeAvailable(benchmark)
  add_executable(bench_gbench bench/bench_gbench.cpp)
  target_link_libraries(bench_gbench PRIVATE ob_lib benchmark::benchmark)
endif()
