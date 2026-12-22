cmake_minimum_required(VERSION 3.21)
project(rate_tracker LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Test)

option(COVERAGE "Enable gcov coverage" OFF)

enable_testing()

add_library(core STATIC
    common/Protocol.h
    common/Protocol.cpp
)
target_include_directories(core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(core PUBLIC Qt6::Core)

add_executable(tests
    tests/test_all.h
    tests/test_all.cpp
)
target_link_libraries(tests PRIVATE core Qt6::Test)

add_test(NAME unit COMMAND tests)

if(COVERAGE)
    foreach(target core tests)
        target_compile_options(${target} PRIVATE --coverage -O0 -g)
        target_link_options(${target} PRIVATE --coverage)
    endforeach()
endif()
