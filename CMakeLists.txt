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
