@echo off
chcp 65001 >nul
cd /d D:\6G_BS_HAL

echo ========================================
echo  6G HAL 编译脚本
echo ========================================
echo.

set GCC=D:\mingw64\bin\gcc.exe

REM 检查 GCC
if not exist "%GCC%" (
    echo [错误] 未找到 GCC: %GCC%
    pause
    exit /b 1
)

if not exist "build" mkdir build

echo [信息] 编译 HAL 主程序...
"%GCC%" -Iinclude -Isrc -std=c11 -o build\bs_hal.exe ^
    src\main\hal_manager.c ^
    src\main\hal_scheduler.c ^
    src\main\main.c ^
    src\hal\rf\rf_control.c ^
    src\hal\antenna\antenna_control.c ^
    src\hal\power\power_manager.c ^
    src\hal\gps\gps_nmea.c ^
    src\hal\sensor\sensor_driver.c ^
    -lm

if %ERRORLEVEL% NEQ 0 (
    echo [错误] 编译失败！
    pause
    exit /b 1
)
echo [信息] 主程序编译成功: build\bs_hal.exe

echo.
echo [信息] 编译测试程序...
"%GCC%" -Iinclude -Isrc -std=c11 -o build\hal_test.exe ^
    src\main\hal_manager.c ^
    src\main\hal_scheduler.c ^
    src\hal\rf\rf_control.c ^
    src\hal\antenna\antenna_control.c ^
    src\hal\power\power_manager.c ^
    src\hal\gps\gps_nmea.c ^
    src\hal\sensor\sensor_driver.c ^
    test\test_runner.c ^
    test\test_rf.c ^
    test\test_antenna.c ^
    test\test_power.c ^
    test\test_gps.c ^
    test\test_sensor.c ^
    -lm

if %ERRORLEVEL% NEQ 0 (
    echo [错误] 测试程序编译失败！
    pause
    exit /b 1
)
echo [信息] 测试程序编译成功: build\hal_test.exe

echo.
echo ========================================
echo  运行测试...
echo ========================================
build\hal_test.exe

echo.
echo ========================================
echo  编译完成！
echo  运行主程序: build\bs_hal.exe
echo ========================================
pause
