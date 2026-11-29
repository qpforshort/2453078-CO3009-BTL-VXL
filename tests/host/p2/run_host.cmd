@echo off
setlocal
set "P2_TEST=%~dp0"
for %%I in ("%~dp0..\..\..") do set "P2_ROOT=%%~fI"
set "P2_BUILD=%P2_ROOT%\work\p2-build"
set "P2_VS="
if not "%~1"=="" set "P2_BUILD=%~f1"
if not exist "%P2_BUILD%" mkdir "%P2_BUILD%"
if errorlevel 1 exit /b 1
where cl >nul 2>nul
if errorlevel 1 (
    for /f "usebackq delims=" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "P2_VS=%%I"
    if not defined P2_VS exit /b 1
)
if defined P2_VS call "%P2_VS%\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
pushd "%P2_BUILD%"
if errorlevel 1 exit /b 1
cl /nologo /TC /std:c11 /W4 /WX /Od /DSCH_HOST_TEST /I"%P2_ROOT%\Core\Inc" "%P2_ROOT%\Core\Src\scheduler.c" "%P2_ROOT%\Core\Src\software_timer.c" "%P2_TEST%test_host.c" /Fe:test_host.exe
if errorlevel 1 (popd & exit /b 1)
test_host.exe
set "P2_RESULT=%ERRORLEVEL%"
popd
exit /b %P2_RESULT%
