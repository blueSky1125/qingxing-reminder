# build.ps1 - 用 PowerShell 跑构建，绕开 Git Bash + cmd 的转义问题
$ErrorActionPreference = "Stop"
$PROJECT = "D:\work\自动提醒"

$vcvars = "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if (-not (Test-Path $vcvars)) {
    Write-Host "vcvars64.bat not found at $vcvars" -ForegroundColor Red
    exit 1
}

# 用 cmd /c 调 vcvars64.bat 拿到环境变量
$tempBat = New-TemporaryFile
@"
@echo off
call "$vcvars" >nul 2>&1
set
"@ | Out-File -FilePath "$($tempBat.FullName).bat" -Encoding ASCII

$envLines = & cmd.exe /c "$($tempBat.FullName).bat"
Remove-Item "$($tempBat.FullName).bat" -Force

foreach ($line in $envLines) {
    if ($line -match '^([^=]+)=(.*)$') {
        [System.Environment]::SetEnvironmentVariable($matches[1], $matches[2], 'Process')
    }
}

Write-Host "Environment loaded. Cl at: $env:VCToolsInstallDir\bin\Hostx64\x64\cl.exe" -ForegroundColor Cyan
if (-not (Test-Path "$env:VCToolsInstallDir\bin\Hostx64\x64\cl.exe")) {
    Write-Host "cl.exe still not found" -ForegroundColor Red
    exit 1
}

# 进入项目目录
Set-Location "D:\work\自动提醒"

if (Test-Path build) {
    Remove-Item build -Recurse -Force
}

# cmake 配置
Write-Host "`n=== cmake configure ===" -ForegroundColor Yellow
& "C:\Program Files\CMake\bin\cmake.exe" -S . -B build -G "Ninja" `
    -DCMAKE_PREFIX_PATH="D:/Qt/6.11.1/msvc2022_64" `
    -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { exit 1 }

# cmake 编译
Write-Host "`n=== cmake build ===" -ForegroundColor Yellow
& "C:\Program Files\CMake\bin\cmake.exe" --build build
if ($LASTEXITCODE -ne 0) { exit 1 }

# 自动复制应用 logo PNG 到 build/bin
$appPng = Join-Path $PROJECT "resources\icons\app.png"
if (Test-Path $appPng) {
    Copy-Item $appPng (Join-Path (Join-Path $PROJECT "build\bin") "app.png") -Force
    Write-Host "Copied app.png to build\bin" -ForegroundColor Gray
}

# 验证产物
$exe = "build\bin\ReminderApp.exe"
if (Test-Path $exe) {
    Write-Host "`n=== BUILD SUCCEEDED ===" -ForegroundColor Green
    Get-Item $exe | Select-Object Name, Length, LastWriteTime | Format-List
} else {
    Write-Host "`n=== exe not found at $exe ===" -ForegroundColor Red
    exit 1
}
