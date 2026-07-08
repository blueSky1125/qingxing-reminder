# release.ps1 - 强提醒 v1.0 一键打包
# 输出：D:\release\ReminderApp\ + D:\release\ReminderApp-v1.0.zip
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.IO.Compression.FileSystem

$PROJECT   = "D:\work\自动提醒"
$QT_BIN    = "D:\Qt\6.11.1\msvc2022_64\bin\windeployqt.exe"
$OUT_DIR   = "D:\release\ReminderApp"
$ZIP_OUT   = "D:\release\ReminderApp-v1.0.zip"

Write-Host "=== ReminderApp v1.0 release build ==="

# 1. 清理旧 release
if (Test-Path $OUT_DIR) {
    Write-Host "清理旧目录：$OUT_DIR"
    cmd /c "rmdir /S /Q `"$OUT_DIR`""
}
cmd /c "mkdir `"$OUT_DIR`"" | Out-Null

# 2. 编译：直接调 cmake 跳过 PS 子进程
Write-Host "[1/4] 编译 release..."
$vcvars = "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
$buildDir = Join-Path $PROJECT "build"
cmd /c "if exist `"$buildDir`" rmdir /S /Q `"$buildDir`"" | Out-Null
cmd /c "call `"$vcvars`" >nul && cmake -S `"$PROJECT`" -B `"$buildDir`" -G Ninja -DCMAKE_PREFIX_PATH=D:/Qt/6.11.1/msvc2022_64 -DCMAKE_BUILD_TYPE=Release && cmake --build `"$buildDir`"" | Out-Null
if ($LASTEXITCODE -ne 0) { throw "build failed (exit=$LASTEXITCODE)" }

# 3. windeployqt
Write-Host "[2/4] 收集 Qt 依赖..."
$exe = Join-Path $PROJECT "build\bin\ReminderApp.exe"
cmd /c "set MSYS2_ARG_CONV_EXCL=* && `"$QT_BIN`" --release --no-translations --no-system-d3d-compiler --no-opengl-sw `"$exe`" 2>&1" | Out-Null
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed (exit=$LASTEXITCODE)" }

# 4. 复制到 release 目录
Write-Host "[3/4] 复制文件..."
cmd /c "xcopy /E /I /Y `"$PROJECT\build\bin`" `"$OUT_DIR`" >nul" | Out-Null
if (Test-Path "$PROJECT\downloads\sqlite3.exe") {
    cmd /c "copy /Y `"$PROJECT\downloads\sqlite3.exe`" `"$OUT_DIR\sqlite3.exe`" >nul" | Out-Null
}

# README
$readme = @'
ReminderApp v1.0 - Smart Forced Reminder for Windows 11

## Start
Double-click ReminderApp.exe.
On first run, data.db is created next to the exe.

## System Tray
The app shows a bell icon in the system tray.
- Left click: show/hide main window
- Right click menu: Open Main / New Reminder / Exit
- Close button on main window: minimize to tray (process keeps running)

## HTTP API
Listens on 127.0.0.1:8732 (loopback only). Full spec: docs/api.md

Examples:
  curl http://127.0.0.1:8732/health
  curl -X POST http://127.0.0.1:8732/tasks ^
    -H "Content-Type: application/json" ^
    -d "{\"content\":\"Meeting\",\"scheduled_at\":\"2026-07-10T10:00:00+08:00\"}"

## Data
- Database: data.db (embedded SQLite) in same dir as exe
- To uninstall: delete the entire exe directory

## Tech
- C++20 + Qt 6.11.1 + MSVC 14.44
- SQLite 3.53.3 (pure C API, statically linked)
- Size: ~1.5MB exe + ~30MB Qt DLLs
- Memory: ~100MB (with Qt framework loaded)
'@
[System.IO.File]::WriteAllText("$OUT_DIR\README.txt", $readme, [System.Text.Encoding]::UTF8)

# 5. 打包 ZIP
Write-Host "[4/4] 打包 ZIP..."
if (Test-Path $ZIP_OUT) { Remove-Item $ZIP_OUT -Force }
[System.IO.Compression.ZipFile]::CreateFromDirectory($OUT_DIR, $ZIP_OUT, [System.IO.Compression.CompressionLevel]::Optimal, $false)
$zipSize = (Get-Item $ZIP_OUT).Length / 1MB
Write-Host ""
Write-Host "=== release 完成 ==="
Write-Host "  部署目录：$OUT_DIR"
Write-Host "  ZIP 包：  $ZIP_OUT ($([Math]::Round($zipSize, 2)) MB)"
Get-ChildItem $OUT_DIR | Select-Object -First 10 | Format-Table Name, Length -AutoSize
