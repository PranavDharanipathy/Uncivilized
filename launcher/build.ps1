# Compiles the launcher with the C# compiler from Visual Studio Build Tools against the .NET Framework that ships with Windows.
param([Parameter(Mandatory)][string]$Roslyn, [string]$Dist)
$ErrorActionPreference = 'Stop'; $root = Split-Path $PSScriptRoot; $dist = if ($Dist) { $Dist } else { "$root\dist" }; $fx = "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319"
Write-Host '== launcher (C#)'
$refs = 'mscorlib.dll','System.dll','System.Core.dll','System.Xml.dll','System.Xaml.dll','WPF\PresentationCore.dll','WPF\PresentationFramework.dll','WPF\WindowsBase.dll',
  'WPF\UIAutomationTypes.dll' | ForEach-Object { "/r:$fx\$_" }
$options = '/nologo','/noconfig','/nostdlib','/target:winexe','/platform:x64','/optimize+','/utf8output','/langversion:latest',"/out:$dist\Uncivilized.exe",
  "/win32icon:$root\assets\icon.ico","/win32manifest:$PSScriptRoot\launcher.manifest","/resource:$PSScriptRoot\Theme.xaml,Theme.xaml"
& $Roslyn @options @refs "$PSScriptRoot\Launcher.cs" "$PSScriptRoot\Controls.cs"
if ($LASTEXITCODE) { throw 'launcher failed' }
New-Item -ItemType Directory -Force "$dist\data\fonts" | Out-Null
Copy-Item "$root\assets\fonts\Baloo2-*.ttf", "$root\assets\fonts\PlusJakartaSans-*.ttf", "$root\assets\fonts-src\OFL_*.txt" "$dist\data\fonts" -Force
Copy-Item "$root\assets\keyart.jpg", "$root\assets\icon.ico", "$root\reference\web\vendor\THREE_LICENSE.txt" "$dist\data" -Force
