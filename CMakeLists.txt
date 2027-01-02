cmake_minimum_required(VERSION 3.19)
project(ChessEngine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/utf-8)
endif()

#AVX2 and friends make the search a lot faster, but the program then needs a CPU from about 2013 or newer.
#Turn off for older ones: -DCHESS_USE_AVX2=OFF. Other processors (e.g. ARM phones) ignore it
option(CHESS_USE_AVX2 "Build for x64 CPUs with AVX2 (faster, won't start on older CPUs)" ON)
if(CHESS_USE_AVX2 AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
    if(MSVC)
        add_compile_options(/arch:AVX2)
    else()
        add_compile_options(-march=x86-64-v3)
    endif()
endif()

add_subdirectory(core)
add_subdirectory(engine)
add_subdirectory(util)
add_subdirectory(flightschool)	#test suite: flightschool executable + library for the GUI launcher

option(CHESS_BUILD_GUI "Build the Qt GUI (needs Qt 6.5 or newer)" ON)
if(CHESS_BUILD_GUI)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)
    qt_standard_project_setup()
    add_subdirectory(gui)
    add_subdirectory(app)
endif()
