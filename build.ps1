# Builds Uncivilized: shaders (fxc) -> game (MSVC C++) -> assets -> launcher (C#). Needs Visual Studio 2022 Build Tools with the C++ workload.
#   .\build.ps1            build into .\dist
#   .\build.ps1 -Assets    also regenerate icon and fonts with the freshly built game
param([switch]$Assets, [switch]$GameOnly)
$ErrorActionPreference = 'Stop'; $root = $PSScriptRoot; $obj = "$root\build"; $dist = "$root\dist"
New-Item -ItemType Directory -Force $obj, $dist, "$dist\data" | Out-Null
$vw = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"; if (-not (Test-Path $vw)) { throw 'Visual Studio 2022 Build Tools were not found.' }
$vs = & $vw -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath; if (-not $vs) { throw 'The C++ build tools workload is not installed.' }
if (-not $env:VCToolsInstallDir) { cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && set" | ForEach-Object { if ($_ -match '^([^=]+)=(.*)$') { Set-Item "env:$($matches[1])" $matches[2] } } }
function Invoke-Tool($exe, $a) { & $exe @a; if ($LASTEXITCODE) { throw "$exe failed ($LASTEXITCODE)" } }

Write-Host '== shaders'
$hlsl = "$root\game\shaders\shaders.hlsl"; $gen = "$obj\shaders.gen.h"
if (-not (Test-Path $gen) -or (Get-Item $hlsl).LastWriteTime -gt (Get-Item $gen).LastWriteTime) {
  $list = @('VS_Mesh','VS_Depth','VS_Points','VS_Stars','VS_Line','VS_Sky','VS_Water','VS_Post') | ForEach-Object { ,@($_, $_, 'vs_5_0', '') }
  $list += @('PS_Ground','PS_Std','PS_Basic','PS_Points','PS_Fly','PS_Stars','PS_Line','PS_Sky','PS_Water','PS_Fx','PS_Post','PS_Down','PS_BlurH','PS_BlurV') | ForEach-Object { ,@($_, $_, 'ps_5_0', '') }
  $list += ,@('PS_PostFx','PS_Post','ps_5_0','FX'); $list += ,@('PS_DepthResolve','PS_DepthResolve','ps_5_0','MSAA')
  $text = foreach ($s in $list) { $o = "$obj\$($s[0]).h"; $fa = @('/nologo','/O3','/T',$s[2],'/E',$s[1],'/Vn',"g_$($s[0])",'/Fh',$o); if ($s[3]) { $fa += '/D'; $fa += "$($s[3])=1" }; $fa += $hlsl
    & fxc @fa | Out-Null; if ($LASTEXITCODE) { throw "shader $($s[0]) failed" }; Get-Content $o -Raw }
  Set-Content $gen ($text -join "`n") -Encoding ascii
}
function Build-Game {
  Write-Host '== game (C++)'
  $icon = Test-Path "$root\assets\icon.ico"; $ra = @('/nologo','/fo',"$obj\game.res"); if ($icon) { $ra += '/dHAVE_ICON' }; $ra += "$root\game\src\game.rc"; Push-Location "$root\game\src"; try { Invoke-Tool rc $ra } finally { Pop-Location }
  $src = Get-ChildItem "$root\game\src\*.cpp" | ForEach-Object FullName
  Invoke-Tool cl (@('/nologo','/std:c++20','/utf-8','/EHsc','/O2','/GL','/Gw','/MT','/MP','/W3','/wd4244','/wd4267','/wd4305','/DNDEBUG','/DUNICODE','/D_UNICODE','/D_CRT_SECURE_NO_WARNINGS',"/I$obj","/Fo$obj\","/Fd$obj\game.pdb",'/Zi',"/Fe$dist\UncivilizedGame.exe") + $src + @("$obj\game.res",'/link','/SUBSYSTEM:WINDOWS','/LTCG','/OPT:REF','/OPT:ICF','/DEBUG',"/PDB:$obj\UncivilizedGame.pdb",'/INCREMENTAL:NO',"/MAP:$obj\UncivilizedGame.map"))
}
Build-Game
if ($Assets -or -not (Test-Path "$root\assets\icon.ico")) {
  Write-Host '== assets'; New-Item -ItemType Directory -Force "$root\assets\fonts" | Out-Null
  $p = Start-Process "$dist\UncivilizedGame.exe" -ArgumentList '--export-assets', "`"$root\assets`"" -Wait -PassThru; if ($p.ExitCode) { throw 'asset export failed' }; Build-Game
}
if (-not $GameOnly) { & "$root\launcher\build.ps1" -Roslyn "$vs\MSBuild\Current\Bin\Roslyn\csc.exe" }
Remove-Item "$dist\*.exp", "$dist\*.lib" -ErrorAction SilentlyContinue
if (Get-Command node -ErrorAction SilentlyContinue) { node "$root\tools\verify\stamp.ts"; if ($LASTEXITCODE) { throw 'stamp failed' } }   # ties this exe to these sources
Remove-Item "$dist\MonkeyGame.exe", "$dist\MonkeySimulator.exe" -ErrorAction SilentlyContinue   # the old names
& "$root\install-command.ps1" -Refresh   # keeps an installed command pointing here
Write-Host "== done: $dist"
