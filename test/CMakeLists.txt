cmake_minimum_required(VERSION 3.14)
project(ESP32MarauderTests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---- GoogleTest ----
find_package(GTest REQUIRED)
include(GoogleTest)

# Mock headers live here (Arduino.h, FS.h, etc.)
set(MOCK_DIR ${CMAKE_CURRENT_SOURCE_DIR}/mocks)

# ---- test_commandline ----
add_executable(test_commandline unit/test_commandline.cpp)
target_include_directories(test_commandline PRIVATE ${MOCK_DIR})
target_link_libraries(test_commandline GTest::GTest GTest::Main)
gtest_discover_tests(test_commandline)

# ---- test_buffer ----
add_executable(test_buffer unit/test_buffer.cpp)
target_include_directories(test_buffer PRIVATE ${MOCK_DIR})
target_link_libraries(test_buffer GTest::GTest GTest::Main)
gtest_discover_tests(test_buffer)

# ---- test_helpers ----
add_executable(test_helpers unit/test_helpers.cpp)
target_include_directories(test_helpers PRIVATE ${MOCK_DIR})
target_link_libraries(test_helpers GTest::GTest GTest::Main)
gtest_discover_tests(test_helpers)
