@echo off
rem Starts Monkey Simulator, building it first if needed. Extra words are ignored.
if not exist "%~dp0dist\MonkeySimulator.exe" powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1"
if not exist "%~dp0dist\MonkeySimulator.exe" exit /b 1
start "" "%~dp0dist\MonkeySimulator.exe"
