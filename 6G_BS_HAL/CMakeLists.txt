cmake_minimum_required(VERSION 3.10)
project(6G_BS_HAL C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# 头文件路径
include_directories(include)

# 源文件
file(GLOB_RECURSE HAL_SOURCES
    src/hal/rf/*.c
    src/hal/antenna/*.c
    src/hal/power/*.c
    src/hal/gps/*.c
    src/hal/sensor/*.c
    src/hal/common/*.c
)

# 生成静态库
add_library(hal_static STATIC ${HAL_SOURCES})

# 主程序
add_executable(bs_hal
    src/main/main.c
    src/main/hal_scheduler.c
)
target_link_libraries(bs_hal hal_static)

# 测试程序
add_executable(hal_test
    test/test_runner.c
    test/test_rf.c
    test/test_antenna.c
    test/test_power.c
    test/test_gps.c
    test/test_sensor.c
)
target_link_libraries(hal_test hal_static)
