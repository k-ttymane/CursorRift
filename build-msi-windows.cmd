@echo off
call "%~dp0build-windows-common.cmd" msi
exit /b %ERRORLEVEL%
