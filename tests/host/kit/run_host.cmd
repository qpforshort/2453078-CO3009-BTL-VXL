@echo off
setlocal
where cl >nul 2>nul
if errorlevel 1 (
  echo Open a Visual Studio Developer Command Prompt and run this script again.
  exit /b 1
)
for %%I in ("%~dp0..\..\..") do set "ROOT=%%~fI"
set "OUT=%ROOT%\work\kit-host"
set "SRC=%ROOT%\Core\Src"
if not exist "%OUT%" mkdir "%OUT%"
pushd "%OUT%" || exit /b 1
cl /nologo /TC /std:c11 /W4 /WX /I"%~dp0hal_mock" /I"%ROOT%\Core\Inc" "%SRC%\module_bus.c" "%~dp0hal_bus_test.c" /Fe:hal_bus_test.exe
if errorlevel 1 goto failed
hal_bus_test.exe
if errorlevel 1 goto failed
cl /nologo /TC /std:c11 /W4 /WX /I"%ROOT%\Core\Inc" "%SRC%\lcd.c" "%~dp0lcd_test.c" /Fe:lcd_test.exe
if errorlevel 1 goto failed
lcd_test.exe
if errorlevel 1 goto failed
for %%M in (0 1) do (
  cl /nologo /TC /std:c11 /W4 /WX /DSCH_HOST_TEST /DFW_DIAGNOSTIC=%%M /I"%ROOT%\Core\Inc" "%SRC%\scheduler.c" "%SRC%\software_timer.c" "%SRC%\global.c" "%SRC%\fsm_automatic.c" "%SRC%\fsm_manual.c" "%SRC%\fsm_tuning.c" "%SRC%\board_io.c" "%SRC%\firmware_app.c" "%SRC%\lcd.c" "%~dp0bringup_test.c" /Fe:bringup-%%M.exe
  if errorlevel 1 goto failed
  bringup-%%M.exe
  if errorlevel 1 goto failed
)
popd
exit /b 0
:failed
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
