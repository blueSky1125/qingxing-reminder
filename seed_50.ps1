# 50 random tasks (English content to avoid PS5.1 UTF-8 parse bugs)
$ErrorActionPreference = "Stop"
$exe = "D:\release\ReminderApp\ReminderApp.exe"
$base = "http://127.0.0.1:8732"

$contents = @(
    "Drink water", "Meeting", "Lunch", "Exercise", "Pickup package", "Reply email", "Weekly report",
    "Submit expense", "Doctor visit", "Dentist", "Pay credit card", "Pay rent",
    "Buy vitamins", "Pay utility", "Pickup JD package", "Parent meeting",
    "Cook dinner", "Laundry", "Clean house", "Walk dog", "Pickup kid", "Buy groceries",
    "Client dinner", "Project PPT", "Fix bug", "Code review", "Release",
    "Buy milk", "Buy eggs", "Buy bread", "Buy fruit", "Pharmacy",
    "Change bulb", "Pay internet", "Fix PC", "Clean inbox", "Organize files",
    "Call mom", "Call dad", "Video conf", "Weekly meeting", "Monthly meeting",
    "Annual review", "Quarterly plan", "Interview", "Sign contract", "Issue invoice"
)

Get-Process -Name ReminderApp -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Seconds 1
$p = Start-Process -FilePath $exe -PassThru -WorkingDirectory "D:\release\ReminderApp"
Write-Host ("PID=" + $p.Id)
Start-Sleep -Seconds 3
for ($i=0; $i -lt 20; $i++) {
    Start-Sleep -Milliseconds 500
    try { $r = Invoke-WebRequest -Uri "$base/health" -UseBasicParsing -TimeoutSec 2; if ($r.StatusCode -eq 200) { break } } catch {}
}

$now = Get-Date
$rng = New-Object System.Random 42

Write-Host "Creating 25 pending..."
for ($i=0; $i -lt 25; $i++) {
    $content = $contents[$rng.Next(0, $contents.Length)]
    $daysOffset = $rng.Next(-14, 8)
    $hour = $rng.Next(8, 22)
    $minute = $rng.Next(0, 60)
    $when = $now.AddDays($daysOffset).Date.AddHours($hour).AddMinutes($minute)
    $body = @{ content = $content; scheduled_at = $when.ToString("yyyy-MM-ddTHH:mm:sszzz") } | ConvertTo-Json -Compress
    try {
        $r = Invoke-WebRequest -Uri "$base/tasks" -Method Post -Body $body -ContentType "application/json; charset=utf-8" -UseBasicParsing -TimeoutSec 5
        Write-Host ("  [P] id=" + ($r.Content | ConvertFrom-Json).id + "  " + $content)
    } catch { Write-Host ("  FAIL: " + $_.Exception.Message) }
}

Write-Host "Creating 25 done..."
for ($i=0; $i -lt 25; $i++) {
    $content = $contents[$rng.Next(0, $contents.Length)]
    $daysOffset = -$rng.Next(1, 30)
    $hour = $rng.Next(8, 22)
    $minute = $rng.Next(0, 60)
    $when = $now.AddDays($daysOffset).Date.AddHours($hour).AddMinutes($minute)
    $body = @{ content = $content; scheduled_at = $when.ToString("yyyy-MM-ddTHH:mm:sszzz") } | ConvertTo-Json -Compress
    try {
        $r = Invoke-WebRequest -Uri "$base/tasks" -Method Post -Body $body -ContentType "application/json; charset=utf-8" -UseBasicParsing -TimeoutSec 5
        $id = ($r.Content | ConvertFrom-Json).id
        Invoke-WebRequest -Uri "$base/tasks/$id" -Method Put -Body '{"status":"done"}' -ContentType "application/json; charset=utf-8" -UseBasicParsing -TimeoutSec 5 | Out-Null
        Write-Host ("  [D] id=$id  " + $content)
    } catch { Write-Host ("  FAIL: " + $_.Exception.Message) }
}

$r = Invoke-WebRequest -Uri "$base/tasks" -UseBasicParsing -TimeoutSec 5
$all = ($r.Content | ConvertFrom-Json)
$pending = ($all | Where-Object { $_.status -eq "pending" }).Count
$done = ($all | Where-Object { $_.status -eq "done" }).Count
Write-Host ("DONE. pending=$pending done=$done total=" + $all.Count)
