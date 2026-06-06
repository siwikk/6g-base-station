@echo off
chcp 65001 >nul
REM 6G基站控制系统 - 启动脚本
cd /d D:\6G_BS_HMI

echo ========================================
echo  6G 基站控制系统 - HMI Web 管理端
echo ========================================
echo.

REM 检查 Maven
where mvn >nul 2>nul
if %ERRORLEVEL% NEQ 0 (
    echo [错误] 未找到 Maven，请确保已安装并配置 PATH
    echo 下载地址: https://maven.apache.org/download.cgi
    pause
    exit /b 1
)

REM 检查 Java
where java >nul 2>nul
if %ERRORLEVEL% NEQ 0 (
    echo [错误] 未找到 Java 17+，请确保已安装并配置 PATH
    echo 下载地址: https://adoptium.net/
    pause
    exit /b 1
)

set REPO_DIR=%cd%\maven

echo [信息] Maven 本地仓库: %REPO_DIR%
echo [信息] 正在编译并启动项目...
echo [信息] 启动成功后访问: http://localhost:8080
echo.

set MAVEN_OPTS=--add-opens java.base/java.time=ALL-UNNAMED

mvn spring-boot:run -Dmaven.repo.local=%REPO_DIR% -Djvm.args="--add-opens java.base/java.time=ALL-UNNAMED"
pause
