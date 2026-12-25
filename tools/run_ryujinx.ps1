# run_ryujinx.ps1 -- starts the game in Ryujinx, waits for the frame loop, and
# captures the window. Run it from the port folder.
param(
  [int]$WaitSeconds = 45,
  [string]$Out = "captures\shot.png"
)

$exe = 'H:\GAMES\Tools\ryujinx-banjo-nx-2026-10-21\build\Ryujinx.exe'
$root = 'H:\GAMES\Cars-Fast-nx\ryujinx_sd'
$nsp = 'H:\GAMES\Cars-Fast-nx\cars_nx.nsp'

Get-Process Ryujinx -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Milliseconds 500

# Renderer output off for the terminal: the guest's own log is debug.log
Start-Process -FilePath $exe -ArgumentList "--root-data-dir", $root, $nsp | Out-Null
Write-Output "started; waiting $WaitSeconds s"
Start-Sleep -Seconds $WaitSeconds

& "$PSScriptRoot\capture_ryujinx.ps1" -Out $Out
