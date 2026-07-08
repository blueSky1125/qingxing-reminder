#!/bin/bash
# release.sh - 强提醒 v1.0 release deploy + zip
# 假设 build 已经完成（在 build/bin/ReminderApp.exe）
# 输出：D:\release\ReminderApp\ + D:\release\ReminderApp-v1.0.zip
set -euo pipefail

PROJECT="D:/work/自动提醒"
QT_BIN="D:/Qt/6.11.1/msvc2022_64/bin/windeployqt.exe"
OUT_DIR="D:/release/ReminderApp"
ZIP_OUT="D:/release/ReminderApp-v1.0.zip"

export MSYS2_ARG_CONV_EXCL='*'
export MSYS_NO_PATHCONV=1

echo "=== ReminderApp v1.0 release deploy ==="

# 检查 build
if [ ! -f "$PROJECT/build/bin/ReminderApp.exe" ]; then
    echo "ERROR: $PROJECT/build/bin/ReminderApp.exe not found. Run build first."
    exit 1
fi

# 1. 清理 + 创建
rm -rf "$OUT_DIR"
mkdir -p "$OUT_DIR"

# 2. windeployqt
echo "[1/3] 收集 Qt 依赖..."
"$QT_BIN" --release --no-translations --no-system-d3d-compiler --no-opengl-sw "$PROJECT/build/bin/ReminderApp.exe" 2>&1 | tail -3

# 3. 复制
echo "[2/3] 复制文件..."
cp -r "$PROJECT/build/bin/." "$OUT_DIR/"
[ -f "$PROJECT/downloads/sqlite3.exe" ] && cp "$PROJECT/downloads/sqlite3.exe" "$OUT_DIR/sqlite3.exe"

# README
cat > "$OUT_DIR/README.txt" << 'README_EOF'
ReminderApp v1.0 - Smart Forced Reminder for Windows 11

## Start
Double-click ReminderApp.exe.
On first run, data.db is created next to the exe.

## System Tray
The app shows a bell icon in the system tray.
- Left click: show/hide main window
- Right click menu: Open Main / New Reminder / Exit
- Close button on main window: minimize to tray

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
README_EOF

# 4. ZIP
echo "[3/3] 打包 ZIP..."
rm -f "$ZIP_OUT"
powershell.exe -NoProfile -Command "Add-Type -AssemblyName System.IO.Compression.FileSystem; [System.IO.Compression.ZipFile]::CreateFromDirectory('$OUT_DIR', '$ZIP_OUT', [System.IO.Compression.CompressionLevel]::Optimal, \$false)" 2>&1 | tail -2

echo ""
echo "=== release 完成 ==="
ls -la "$OUT_DIR" | head -15
echo ""
echo "ZIP: $ZIP_OUT"
ls -la "$ZIP_OUT"
