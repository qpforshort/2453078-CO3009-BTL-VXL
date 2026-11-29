@echo off
setlocal
set "P3_TEST=%~dp0"
for %%I in ("%~dp0..\..\..") do set "P3_ROOT=%%~fI"
set "P3_BUILD=%P3_ROOT%\work\p3-build"
set "P3_VS="
if not "%~1"=="" set "P3_BUILD=%~f1"
if not exist "%P3_BUILD%" mkdir "%P3_BUILD%"
if errorlevel 1 exit /b 1
where cl >nul 2>nul
if errorlevel 1 (
    for /f "usebackq delims=" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "P3_VS=%%I"
    if not defined P3_VS exit /b 1
)
if defined P3_VS call "%P3_VS%\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
pushd "%P3_BUILD%"
if errorlevel 1 exit /b 1
cl /nologo /TC /std:c11 /W4 /WX /Od /DSCH_HOST_TEST /I"%P3_ROOT%\Core\Inc" "%P3_ROOT%\Core\Src\scheduler.c" "%P3_ROOT%\Core\Src\software_timer.c" "%P3_ROOT%\Core\Src\global.c" "%P3_ROOT%\Core\Src\fsm_automatic.c" "%P3_ROOT%\Core\Src\fsm_manual.c" "%P3_ROOT%\Core\Src\fsm_tuning.c" "%P3_TEST%test_host.c" /Fe:test_p3.exe
if errorlevel 1 (popd & exit /b 1)
test_p3.exe
set "P3_RESULT=%ERRORLEVEL%"
popd
exit /b %P3_RESULT%
