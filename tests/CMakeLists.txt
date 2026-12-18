cmake_minimum_required(VERSION 3.21)
project(StudentProjectsTests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.3 REQUIRED COMPONENTS Test)

add_library(project_model STATIC ../project.cpp)
target_include_directories(project_model PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")

option(PROJECT_ENABLE_COVERAGE "Instrument the model for GCC coverage" OFF)
if(PROJECT_ENABLE_COVERAGE)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        message(FATAL_ERROR "PROJECT_ENABLE_COVERAGE requires GCC and gcov.")
    endif()
    target_compile_options(project_model PRIVATE --coverage)
    target_link_options(project_model INTERFACE --coverage)
endif()

add_executable(project_model_tests project_model_tests.cpp)
set_target_properties(project_model_tests PROPERTIES AUTOMOC ON)
target_link_libraries(project_model_tests PRIVATE project_model Qt6::Test)

enable_testing()
add_test(NAME project_model_tests COMMAND project_model_tests)
