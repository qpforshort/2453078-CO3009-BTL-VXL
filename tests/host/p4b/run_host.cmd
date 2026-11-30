@echo off
setlocal
set "P4B_TEST=%~dp0"
for %%I in ("%~dp0..\..\..") do set "P4B_ROOT=%%~fI"
set "P4B_BUILD=%P4B_ROOT%\work\p4b-build"
set "P4B_VS="
if not "%~1"=="" set "P4B_BUILD=%~f1"
if not exist "%P4B_BUILD%" mkdir "%P4B_BUILD%"
if errorlevel 1 exit /b 1
where cl >nul 2>nul
if errorlevel 1 (
    for /f "usebackq delims=" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "P4B_VS=%%I"
    if not defined P4B_VS exit /b 1
)
if defined P4B_VS call "%P4B_VS%\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
pushd "%P4B_BUILD%"
if errorlevel 1 exit /b 1
cl /nologo /TC /std:c11 /W4 /WX /Od /DSCH_HOST_TEST /I"%P4B_ROOT%\Core\Inc" "%P4B_ROOT%\Core\Src\scheduler.c" "%P4B_ROOT%\Core\Src\software_timer.c" "%P4B_ROOT%\Core\Src\global.c" "%P4B_ROOT%\Core\Src\fsm_automatic.c" "%P4B_ROOT%\Core\Src\fsm_manual.c" "%P4B_ROOT%\Core\Src\fsm_tuning.c" "%P4B_ROOT%\Core\Src\board_io.c" "%P4B_TEST%test_host.c" /Fe:test_p4b.exe
if errorlevel 1 (popd & exit /b 1)
test_p4b.exe
set "P4B_RESULT=%ERRORLEVEL%"
popd
exit /b %P4B_RESULT%

