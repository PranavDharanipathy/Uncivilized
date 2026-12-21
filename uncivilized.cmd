@echo off
rem Starts Uncivilized, rebuilding it first when the sources are newer than the program. The work is in start.ps1. Extra words go to it (-Check starts nothing).
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0start.ps1" %*
exit /b %errorlevel%
