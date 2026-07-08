# run_release.ps1 - 调用 release.bat 不被 PS 5.1 中文路径解析卡住
$ErrorActionPreference = "Stop"
$bat = "D:\work\自动提醒\release.bat"
# Start-Process 启动 bat，-Wait 同步等待
$proc = Start-Process -FilePath "cmd.exe" -ArgumentList "/c", "`"$bat`"" -Wait -PassThru -NoNewWindow
exit $proc.ExitCode
