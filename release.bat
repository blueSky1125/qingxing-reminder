@echo off
REM release.bat - 强提醒 v1.0 一键打包
REM 用 subst 分配 ASCII 盘符 X: 绕开 cmd 中文路径解析问题

setlocal
chcp 65001 >nul

set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
set "QT_BIN=D:\Qt\6.11.1\msvc2022_64\bin\windeployqt.exe"

echo === ReminderApp v1.0 release build ===

REM 用 subst 分配盘符 X: -> D:\work\自动提醒
subst X: /D >nul 2>&1
subst X: "D:\work\自动提醒"
if errorlevel 1 (echo subst failed & exit /b 1)

set "X_BIN=X:\build\bin"
set "X_BIN_REMINDERAPP=%X_BIN%\ReminderApp.exe"
set "OUT_DIR=D:\release\ReminderApp"
set "ZIP_OUT=D:\release\ReminderApp-v1.0.zip"

REM 1. 清理旧 release
if exist "%OUT_DIR%" rmdir /S /Q "%OUT_DIR%"
mkdir "%OUT_DIR%" 2>nul

REM 2. 编译
echo [1/4] 编译 release...
cd /d X:\
if exist X:\build rmdir /S /Q X:\build
call "%VCVARS%" >nul
if errorlevel 1 (echo vcvars failed & goto cleanup)
cmake -S X:\ -B X:\build -G Ninja -DCMAKE_PREFIX_PATH=D:/Qt/6.11.1/msvc2022_64 -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 (echo cmake configure failed & goto cleanup)
cmake --build X:\build
if errorlevel 1 (echo build failed & goto cleanup)

REM 3. windeployqt
echo [2/4] 收集 Qt 依赖...
"%QT_BIN%" --release --no-translations --no-system-d3d-compiler --no-opengl-sw "%X_BIN_REMINDERAPP%"

REM 4. 复制
echo [3/4] 复制文件...
xcopy /E /I /Y "%X_BIN%\*" "%OUT_DIR%\" >nul
if exist "X:\downloads\sqlite3.exe" copy /Y "X:\downloads\sqlite3.exe" "%OUT_DIR%\sqlite3.exe" >nul

REM README
> "%OUT_DIR%\README.txt" (
echo ReminderApp v1.0 - Smart Forced Reminder for Windows 11
echo.
echo ## Start
echo Double-click ReminderApp.exe.
echo On first run, data.db is created next to the exe.
echo.
echo ## System Tray
echo The app shows a bell icon in the system tray.
echo - Left click: show/hide main window
echo - Right click menu: Open Main / New Reminder / Exit
echo - Close button on main window: minimize to tray
echo.
echo ## HTTP API
echo Listens on 127.0.0.1:8732 (loopback only). Full spec: docs/api.md
echo.
echo Examples:
echo   curl http://127.0.0.1:8732/health
echo   curl -X POST http://127.0.0.1:8732/tasks ^
echo     -H "Content-Type: application/json" ^
echo     -d "{\"content\":\"Meeting\",\"scheduled_at\":\"2026-07-10T10:00:00+08:00\"}"
echo.
echo ## Data
echo - Database: data.db (embedded SQLite) in same dir as exe
echo - To uninstall: delete the entire exe directory
echo.
echo ## Tech
echo - C++20 + Qt 6.11.1 + MSVC 14.44
echo - SQLite 3.53.3 (pure C API, statically linked)
echo - Size: ~1.5MB exe + ~30MB Qt DLLs
echo - Memory: ~100MB (with Qt framework loaded)
)

REM 5. ZIP
echo [4/4] 打包 ZIP...
if exist "%ZIP_OUT%" del /F "%ZIP_OUT%"
powershell.exe -NoProfile -Command "Compress-Archive -Path '%OUT_DIR%' -DestinationPath '%ZIP_OUT%' -CompressionLevel Optimal" >nul 2>&1
if errorlevel 1 (echo zip failed & goto cleanup)

echo.
echo === release 完成 ===
echo   部署目录：%OUT_DIR%
echo   ZIP 包：  %ZIP_OUT%
dir "%OUT_DIR%\*" /B
for %%A in ("%ZIP_OUT%") do echo   ZIP 大小：%%~zA bytes

:cleanup
subst X: /D >nul 2>&1
endlocal
