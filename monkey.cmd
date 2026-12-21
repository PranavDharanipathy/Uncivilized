@echo off
rem The game's old name. Kept so that a `monkey` command installed earlier keeps working.
call "%~dp0uncivilized.cmd" %*
exit /b %errorlevel%
