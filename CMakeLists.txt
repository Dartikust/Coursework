cmake_minimum_required(VERSION 3.21)
project(StudentProjects LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_library(project_model STATIC project.cpp)
qt_add_executable(project_qt WIN32 main.cpp)
target_link_libraries(project_qt PRIVATE project_model Qt6::Widgets)

if(MSVC)
    target_compile_options(project_qt PRIVATE /utf-8)
endif()

option(BUILD_TESTING "Build the model tests" OFF)
option(PROJECT_ENABLE_COVERAGE "Instrument the model for GCC coverage" OFF)

if(PROJECT_ENABLE_COVERAGE)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        message(FATAL_ERROR "PROJECT_ENABLE_COVERAGE requires GCC and gcov.")
    endif()
    target_compile_options(project_model PRIVATE --coverage)
    target_link_options(project_model INTERFACE --coverage)
endif()

if(BUILD_TESTING)
    find_package(Qt6 6.3 REQUIRED COMPONENTS Test)
    enable_testing()
    add_executable(project_model_tests tests/project_model_tests.cpp)
    set_target_properties(project_model_tests PROPERTIES AUTOMOC ON)
    target_include_directories(project_model_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(project_model_tests PRIVATE project_model Qt6::Test)
    add_test(NAME project_model_tests COMMAND project_model_tests)
endif()
