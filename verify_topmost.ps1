Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public class W {
  public delegate bool EnumWindowsProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumWindowsProc cb, IntPtr l);
  [DllImport("user32.dll")] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern int GetWindowTextLength(IntPtr h);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern int GetWindowLong(IntPtr h, int n);
  public const int GWL_EXSTYLE = -20;
  public const int WS_EX_TOPMOST = 0x0008;
  public static List<IntPtr> GetHandlesByPid(uint pid) {
    var r = new List<IntPtr>();
    EnumWindows(delegate(IntPtr h, IntPtr l) {
      uint p; GetWindowThreadProcessId(h, out p);
      if (p == pid && IsWindowVisible(h)) r.Add(h);
      return true;
    }, IntPtr.Zero);
    return r;
  }
  public static string GetTitle(IntPtr h) {
    int len = GetWindowTextLength(h);
    if (len == 0) return "";
    var sb = new StringBuilder(len + 1);
    GetWindowText(h, sb, sb.Capacity);
    return sb.ToString();
  }
  public static bool IsTopmost(IntPtr h) {
    return (GetWindowLong(h, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
  }
}
'@

# 用相对路径，避开 PowerShell 对中文路径的转义问题
Set-Location "D:\work\自动提醒"
$exePath = ".\build\bin\ReminderApp.exe"

$p = Start-Process -FilePath $exePath -PassThru -WorkingDirectory "D:\work\自动提醒\build\bin"
Start-Sleep -Milliseconds 1500

if ($null -eq $p -or $p.ExitCode -ne $null) {
    $p = Get-Process -Name ReminderApp -ErrorAction SilentlyContinue | Select-Object -First 1
}
if ($null -eq $p) { Write-Host "FAILED: process not running"; exit 1 }
Write-Host ("PID=" + $p.Id)

Start-Sleep -Seconds 5
$hs = [W]::GetHandlesByPid([uint32]$p.Id)
Write-Host ("[T+5s] windows=" + $hs.Count)
foreach ($h in $hs) {
    $title = [W]::GetTitle($h)
    $topmost = [W]::IsTopmost($h)
    $hhex = "0x{0:X}" -f $h.ToInt64()
    Write-Host ("  hwnd=" + $hhex + "  topmost=" + $topmost + "  title='" + $title + "'")
}

Get-Process -Name ReminderApp -ErrorAction SilentlyContinue | Stop-Process -Force
