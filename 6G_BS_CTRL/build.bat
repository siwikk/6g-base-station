@echo off
chcp 65001 >nul
cd /d D:\6G_BS_CTRL

echo ========================================
echo  基站核心控制模块 - 编译脚本
echo ========================================
echo.

set GCC=D:\mingw64\bin\gcc.exe

if not exist "build" mkdir build

echo [信息] 编译中...
"%GCC%" -Iinclude -Isrc -std=c11 -o build\bs_ctrl.exe ^
    src\main\ctrl_manager.c ^
    src\main\main.c ^
    src\core\fsm\bs_state_machine.c ^
    src\core\config\bs_config_manager.c ^
    src\core\remote\bs_remote_ctrl.c ^
    src\core\ota\bs_ota_manager.c

if %ERRORLEVEL% NEQ 0 (
    echo [错误] 编译失败！
    pause
    exit /b 1
)

echo [信息] 编译成功: build\bs_ctrl.exe
echo.
echo [信息] 运行主程序...
echo.
build\bs_ctrl.exe
pause
