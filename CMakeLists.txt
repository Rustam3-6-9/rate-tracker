cmake_minimum_required(VERSION 3.21)
project(rate_tracker LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Network Widgets Test)

option(COVERAGE "Enable gcov coverage" OFF)

enable_testing()

add_library(core STATIC
    common/Protocol.h
    common/Protocol.cpp
    server/RateApi.h
    server/RateApi.cpp
    server/Server.h
    server/Server.cpp
)
target_include_directories(core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(core PUBLIC Qt6::Core Qt6::Network)

add_library(gui STATIC
    client/Client.h
    client/Client.cpp
    client/MainWindow.h
    client/MainWindow.cpp
)
target_link_libraries(gui PUBLIC core Qt6::Widgets)

add_executable(server server/main.cpp)
target_link_libraries(server PRIVATE core)

add_executable(client client/main.cpp)
target_link_libraries(client PRIVATE gui)

add_executable(tests
    tests/test_all.h
    tests/test_all.cpp
)
target_link_libraries(tests PRIVATE core gui Qt6::Test)

add_test(NAME unit COMMAND tests)
set_tests_properties(unit PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

if(COVERAGE)
    foreach(target core gui tests)
        target_compile_options(${target} PRIVATE --coverage -O0 -g)
        target_link_options(${target} PRIVATE --coverage)
    endforeach()
endif()