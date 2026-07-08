@echo off
setlocal

set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VCVARS%" (
    echo vcvars64.bat not found
    exit /b 1
)

call "%VCVARS%" >nul 2>&1
if errorlevel 1 (
    echo vcvars64.bat failed
    exit /b 1
)

cd /d "D:\work\×Ô¶¯ÌáÐÑ"
if exist build rmdir /s /q build

echo === cmake configure ===
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="D:/Qt/6.11.1/msvc2022_64"
if errorlevel 1 exit /b 1

echo === cmake build ===
cmake --build build --config Release
if errorlevel 1 exit /b 1

echo.
echo === BUILD SUCCEEDED ===
dir /b build\bin\Release\ReminderApp.exe 2>nul
if errorlevel 1 dir /b build\bin\ReminderApp.exe
