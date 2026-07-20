@echo off
setlocal

set "CMAKE=cmake"
where cmake >nul 2>nul
if errorlevel 1 (
  set "CMAKE=C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
)

if not exist "%CMAKE%" (
  where cmake >nul 2>nul
  if errorlevel 1 (
    echo [ERROR] CMake was not found. Install CMake 3.22+ or add it to PATH.
    exit /b 1
  )
  set "CMAKE=cmake"
)

"%CMAKE%" -S . -B build -G "Visual Studio 17 2022" -A x64
if errorlevel 1 exit /b 1

"%CMAKE%" --build build --config Release --parallel
if errorlevel 1 exit /b 1

echo.
echo Build complete:
echo   build\Release\CubeWorld_Beta_Trainer.exe
endlocal
