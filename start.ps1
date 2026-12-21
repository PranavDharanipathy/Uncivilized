# Starts Uncivilized, and first rebuilds it if any source is newer than the program, so the command always runs the current code.
#   start.ps1          rebuild if needed, then start
#   start.ps1 -Check   say whether it is up to date and start nothing
param([switch]$Check)
$ErrorActionPreference = 'Stop'; $root = $PSScriptRoot; $launcher = "$root\dist\Uncivilized.exe"; $game = "$root\dist\UncivilizedGame.exe"
function Test-Stale {
  if (-not (Test-Path $launcher) -or -not (Test-Path $game)) { return 'the program is not built yet' }
  $built = (Get-Item $launcher, $game | Measure-Object LastWriteTime -Minimum).Minimum
  $src = @(Get-ChildItem "$root\game\src", "$root\game\shaders", "$root\launcher" -File -Recurse -Include *.cpp, *.h, *.hlsl, *.rc, *.manifest, *.cs, *.xaml, *.ps1 -ErrorAction SilentlyContinue) + (Get-Item "$root\build.ps1")
  $new = $src | Where-Object { $_.Name -ne 'test.ps1' -and $_.LastWriteTime -gt $built } | Select-Object -First 1
  if ($new) { return "$($new.Name) is newer than the program" }
}
$why = Test-Stale
if ($Check) { if ($why) { Write-Host "needs a rebuild: $why" } else { Write-Host 'up to date' }; exit 0 }
if ($why) {
  if (Get-Process Uncivilized, UncivilizedGame -ErrorAction SilentlyContinue) { Write-Host "Uncivilized is already running, so it cannot be rebuilt now ($why). Close it and run this again for the new version." -ForegroundColor Yellow }
  else {
    Write-Host "Building Uncivilized ($why)..."; New-Item -ItemType Directory -Force "$root\build" | Out-Null; $log = "$root\build\last-build.log"
    $p = Start-Process powershell -ArgumentList '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$root\build.ps1`"" -Wait -PassThru -NoNewWindow -RedirectStandardOutput $log -RedirectStandardError "$log.err"
    if ($p.ExitCode -or (Test-Stale)) {
      Write-Host 'The build failed. The end of the log:' -ForegroundColor Red; Get-Content $log, "$log.err" -Tail 12 | ForEach-Object { Write-Host "  $_" }
      if (-not (Test-Path $launcher)) { exit 1 }
      Write-Host 'Starting the previous build instead; it does NOT have your latest changes.' -ForegroundColor Yellow
    }
  }
}
Start-Process $launcher
