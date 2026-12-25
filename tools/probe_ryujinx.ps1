# probe_ryujinx.ps1 -- what Ryujinx processes exist and what are their windows.
$all = Get-Process | Where-Object { $_.ProcessName -like '*Ryujinx*' }
if (-not $all) { Write-Output "no Ryujinx process" }
foreach ($p in $all) {
  Write-Output ("pid={0} name={1} hwnd=0x{2:X} title='{3}' responding={4}" -f $p.Id, $p.ProcessName, $p.MainWindowHandle, $p.MainWindowTitle, $p.Responding)
}
Write-Output "--- debug.log ---"
$log = 'H:\GAMES\Cars-Fast-nx\ryujinx_sd\sdcard\switch\cars_nx\debug.log'
if (Test-Path $log) {
  Write-Output ("mtime " + (Get-Item $log).LastWriteTime + " size " + (Get-Item $log).Length)
  Get-Content $log -Tail 3
}
