# Makes `uncivilized` work in any terminal, by putting a small launcher in a personal folder that is on your PATH. Removes the launcher for its old name, `monkey`.
#   install-command.ps1             install; adds %USERPROFILE%\bin to your PATH if none of the usual folders is there
#   install-command.ps1 -Refresh    only re-point launchers that already exist (build.ps1 does this, so they follow this folder)
#   install-command.ps1 -Dir <dir>  install into <dir> and touch no PATH (used by the tests)
param([switch]$Refresh, [string]$Dir)
$ErrorActionPreference = 'Stop'
$names = @('uncivilized'); $old = @('monkey')   # old: launchers this script once made, now removed
function Write-Shim($dir, $name) {
  $target = "$PSScriptRoot\$name.cmd"
  $lines = '@echo off', "if not exist `"$target`" (echo ${name}: $target is missing. Run install-command.ps1 from the Uncivilized folder again. & exit /b 1)", "call `"$target`" %*", 'exit /b %errorlevel%'
  Set-Content "$dir\$name.cmd" $lines -Encoding ascii
}
function Remove-Old($dir) { foreach ($n in $old) { $f = "$dir\$n.cmd"; if ((Test-Path $f) -and ((Get-Content $f -Raw) -match 'Uncivilized')) { Remove-Item $f } } }   # only our own
if ($Dir) { New-Item -ItemType Directory -Force $Dir | Out-Null; $names | ForEach-Object { Write-Shim $Dir $_ }; Remove-Old $Dir; exit 0 }
$path = [Environment]::GetEnvironmentVariable('Path', 'User') -split ';' | Where-Object { $_ } | ForEach-Object { $_.TrimEnd('\') }
$dirs = "$HOME\bin", "$HOME\.local\bin", "$env:LOCALAPPDATA\Microsoft\WindowsApps"
if ($Refresh) { foreach ($d in ($dirs | Where-Object { $path -contains $_ })) { if ((Test-Path "$d\monkey.cmd") -and ((Get-Content "$d\monkey.cmd" -Raw) -match 'Uncivilized')) { Write-Shim $d $names[0] }; foreach ($n in $names) { if (Test-Path "$d\$n.cmd") { Write-Shim $d $n } }; Remove-Old $d }; exit 0 }
$target = $dirs | Where-Object { $path -contains $_ } | Select-Object -First 1
if (-not $target) {
  $target = "$HOME\bin"; New-Item -ItemType Directory -Force $target | Out-Null
  [Environment]::SetEnvironmentVariable('Path', (($path + $target) -join ';'), 'User'); Write-Host "Added $target to your PATH. Open a new terminal for it to take effect."
}
foreach ($n in $names) { Write-Shim $target $n }; foreach ($d in $dirs) { Remove-Old $d }
Write-Host "Installed in $target. Type: uncivilized"
