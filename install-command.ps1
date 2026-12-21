# Makes `uncivilized` work in any terminal, by adding a small launcher to a personal folder that is already on your PATH.
$ErrorActionPreference = 'Stop'
$path = [Environment]::GetEnvironmentVariable('Path', 'User') -split ';' | ForEach-Object { $_.TrimEnd('\') }
$dir = "$HOME\bin", "$HOME\.local\bin", "$env:LOCALAPPDATA\Microsoft\WindowsApps" | Where-Object { $path -contains $_ } | Select-Object -First 1
if (-not $dir) { throw "None of your personal command folders is on your PATH. Add $HOME\bin to it, then run this again." }
New-Item -ItemType Directory -Force $dir | Out-Null
Set-Content "$dir\uncivilized.cmd" "@call `"$PSScriptRoot\uncivilized.cmd`"" -Encoding ascii
Write-Host "Installed in $dir. Type: uncivilized"
