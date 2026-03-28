@echo off
setlocal EnableDelayedExpansion
cd /d "%~dp0"

echo === Jsonable Build and Benchmark ===

:: Visual Studio 찾기
set "VS_INSTALL_PATH="
if exist "C:\Program Files\Microsoft Visual Studio\18\Insiders" (
    set "VS_INSTALL_PATH=C:\Program Files\Microsoft Visual Studio\18\Insiders"
) else if exist "C:\Program Files\Microsoft Visual Studio\2022\Community" (
    set "VS_INSTALL_PATH=C:\Program Files\Microsoft Visual Studio\2022\Community"
) else if exist "C:\Program Files\Microsoft Visual Studio\2022\Professional" (
    set "VS_INSTALL_PATH=C:\Program Files\Microsoft Visual Studio\2022\Professional"
) else if exist "C:\Program Files\Microsoft Visual Studio\2022\Enterprise" (
    set "VS_INSTALL_PATH=C:\Program Files\Microsoft Visual Studio\2022\Enterprise"
) else (
    echo Visual Studio not found.
    exit /b 1
)
echo VS: !VS_INSTALL_PATH!

call "!VS_INSTALL_PATH!\VC\Auxiliary\Build\vcvarsall.bat" x64
if errorlevel 1 ( echo vcvarsall failed & exit /b 1 )

:: 빌드 디렉토리
set "BUILD_DIR=%~1"
if "%BUILD_DIR%"=="" set "BUILD_DIR=build_bench"

if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"
cd "%BUILD_DIR%"

:: CMake 구성
cmake .. -DCMAKE_BUILD_TYPE=Release %~2
if errorlevel 1 ( echo CMake failed & exit /b 1 )

:: MSBuild Release
MSBuild jsonable_unittest.vcxproj /p:Configuration=Release /p:Platform=x64 /m /v:minimal
if errorlevel 1 ( echo Build failed & exit /b 1 )

echo.
echo === Running Benchmark ===
Release\jsonable_unittest.exe --gtest_filter=BenchmarkTest.*
echo.
echo === Running All Tests ===
Release\jsonable_unittest.exe
exit /b %errorlevel%
