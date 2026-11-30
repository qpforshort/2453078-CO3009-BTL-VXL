@echo off
setlocal
set "P4C_TEST=%~dp0"
for %%I in ("%~dp0..\..\..") do set "P4C_ROOT=%%~fI"
set "P4C_BUILD=%P4C_ROOT%\work\p4c-build"
set "P4C_VS="
if not "%~1"=="" set "P4C_BUILD=%~f1"
if not exist "%P4C_BUILD%" mkdir "%P4C_BUILD%"
if errorlevel 1 exit /b 1
where cl >nul 2>nul
if errorlevel 1 (
    for /f "usebackq delims=" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "P4C_VS=%%I"
    if not defined P4C_VS exit /b 1
)
if defined P4C_VS call "%P4C_VS%\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
pushd "%P4C_BUILD%"
if errorlevel 1 exit /b 1
cl /nologo /TC /std:c11 /W4 /WX /Od /DSCH_HOST_TEST /I"%P4C_ROOT%\Core\Inc" "%P4C_ROOT%\Core\Src\scheduler.c" "%P4C_ROOT%\Core\Src\module_io.c" "%P4C_TEST%test_host.c" /Fe:test_p4c.exe
if errorlevel 1 (popd & exit /b 1)
test_p4c.exe
set "P4C_RESULT=%ERRORLEVEL%"
popd
exit /b %P4C_RESULT%


