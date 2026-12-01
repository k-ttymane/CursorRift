@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "MODE=%~1"
if /i "%MODE%"=="portable" goto mode_ok
if /i "%MODE%"=="msi" goto mode_ok
echo ERROR: Expected portable or msi.
set "RC=2"
goto finish
:mode_ok
pushd "%~dp0" || goto bad_directory
if not exist "build-logs\" mkdir "build-logs"
if not exist "build-logs\" goto bad_log_directory
set "LOG=build-logs\windows-%MODE%.log"
if not defined MSYS2_ROOT set "MSYS2_ROOT=C:\msys64"
set "BASH_EXE=%MSYS2_ROOT%\usr\bin\bash.exe"
set "MSYSTEM=UCRT64"
set "MSYS2_PATH_TYPE=minimal"
set "CHERE_INVOKING=1"
>"%LOG%" echo CursorRift Windows %MODE% build - %DATE% %TIME%
if errorlevel 1 goto bad_log_directory
>>"%LOG%" echo MSYS2 root: "%MSYS2_ROOT%"
if not exist "%BASH_EXE%" goto missing_msys

echo Building CursorRift ^(%MODE%^)...
echo Output is being saved to "%CD%\%LOG%".
echo The complete output will be shown when the build finishes.
"%BASH_EXE%" --noprofile --norc ./build-local.sh "%MODE%" >>"%LOG%" 2>&1
set "RC=%ERRORLEVEL%"
goto report

:missing_msys
>>"%LOG%" echo ERROR: MSYS2 bash not found at "%BASH_EXE%".
>>"%LOG%" echo Install MSYS2 and its packages as described in README.md.
>>"%LOG%" echo For a custom location, set MSYS2_ROOT before running this launcher.
set "RC=1"
goto report

:report
>>"%LOG%" echo.
>>"%LOG%" echo Windows launcher exit code: %RC%
echo.
type "%LOG%"
echo.
if "%RC%"=="0" (
    echo SUCCESS. See the build directory for output.
) else (
    echo FAILED ^(exit %RC%^). Do not use old build artifacts.
)
echo Log: "%CD%\%LOG%"
popd
goto finish

:bad_log_directory
echo ERROR: Cannot create or write the build log. Extract the ZIP to a writable folder.
set "RC=1"
popd
goto finish

:bad_directory
echo ERROR: Cannot open the CursorRift source folder.
set "RC=1"

:finish
echo.
pause
endlocal & exit /b %RC%
