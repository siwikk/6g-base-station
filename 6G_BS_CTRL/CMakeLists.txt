cmake_minimum_required(VERSION 3.10)
project(6G_BS_CTRL C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

include_directories(include)

file(GLOB_RECURSE CTRL_SOURCES
    src/core/fsm/*.c
    src/core/config/*.c
    src/core/remote/*.c
    src/core/ota/*.c
)

add_library(ctrl_static STATIC ${CTRL_SOURCES})

add_executable(bs_ctrl
    src/main/main.c
    src/main/ctrl_manager.c
)
target_link_libraries(bs_ctrl ctrl_static)
