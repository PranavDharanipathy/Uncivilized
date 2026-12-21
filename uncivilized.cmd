@echo off
rem Starts Uncivilized, building it first if needed. Extra words are ignored.
if not exist "%~dp0dist\Uncivilized.exe" powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1"
if not exist "%~dp0dist\Uncivilized.exe" exit /b 1
start "" "%~dp0dist\Uncivilized.exe"
