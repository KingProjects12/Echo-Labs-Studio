@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0" || exit /b 1
if not exist "Echo Labs Studio.exe" goto incomplete
if not exist "runtime.txt" goto incomplete
if exist "CodeLyricsStudio.exe" goto mixed
if "%~1"=="" goto help
set "src=%~f1"
if not exist "%src%\CodeLyricsStudio.exe" goto help
echo Preparing Echo Labs Studio 0.9.3 from your local 0.9.2 runtime.
for /f "usebackq delims=" %%F in ("runtime.txt") do (
    if not exist "%src%\%%F" (
        echo Required file missing in the original folder: %%F
        goto failed
    )
    if exist "%%F" goto mixed
)
for /f "usebackq delims=" %%F in ("runtime.txt") do (
    if not exist "%%~dpF." md "%%~dpF" >nul 2>nul
    copy /b /y "%src%\%%F" "%%F" >nul
    if errorlevel 1 goto failed
    if not exist "%%F" goto failed
)
echo Ready. Open Echo Labs Studio.exe in the 0.9.3 folder.
exit /b 0
:help
echo Drop the original 0.9.2 folder containing CodeLyricsStudio.exe onto Prepare.cmd.
goto stop
:mixed
echo Existing runtime or previous installation detected. Extract the update into an empty folder.
goto stop
:incomplete
echo Extract the entire update ZIP first.
goto stop
:failed
echo Check the selected 0.9.2 folder, free space and write access. Retry in a new, empty folder.
:stop
if not defined ECHO_PREPARE_TEST pause
exit /b 1
