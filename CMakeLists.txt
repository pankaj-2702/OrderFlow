cmake_minimum_required(VERSION 3.20)

project(OrderFlow LANGUAGES CXX)

find_package(GTest REQUIRED)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(
    orderflow_engine
    engine/src/engine/MatchingEngine.cpp
    engine/src/book/OrderBook.cpp
    engine/src/queue/CommandQueue.cpp
)

target_include_directories(
    orderflow_engine
    PUBLIC
    engine/include
)

enable_testing()

add_executable(
    orderflow_tests
    engine/tests/test_orderbook.cpp
    engine/tests/test_matching_engine.cpp
    engine/tests/test_command_queue.cpp
)

target_link_libraries(
    orderflow_tests
    PRIVATE
    orderflow_engine
    GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(orderflow_tests)