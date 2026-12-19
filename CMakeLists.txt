cmake_minimum_required(VERSION 4.0)
project(controllerToKeyboardCompatibilityLayer)

set(CMAKE_CXX_STANDARD 20)

if(WIN32)
    message(FATAL_ERROR "Only Linux is supported")
endif ()
if(UNIX AND APPLE)
    message(FATAL_ERROR "Only Linux is supported")
endif ()

find_package(SDL3 CONFIG QUIET)
if(NOT SDL3_FOUND)
    message("SDL3 not found installed on local system, downloading...")
    fetchcontent_declare(
            SDL3
            GIT_REPOSITORY https://github.com/libsdl-org/SDL
            GIT_TAG release-3.4.14
    )

    fetchcontent_makeavailable(SDL3)
endif ()

add_executable(ackcl main.cpp)
target_link_libraries(ackcl PRIVATE SDL3::SDL3)
