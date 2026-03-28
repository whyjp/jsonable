@echo off
cd /d "%~dp0"
set VS_PATH=C:\Program Files\Microsoft Visual Studio\18\Insiders
call "%VS_PATH%\VC\Auxiliary\Build\vcvarsall.bat" x64
if not exist build_yyjson mkdir build_yyjson
cd build_yyjson
cmake .. -DJSONABLE_USE_YYJSON=ON -DCMAKE_BUILD_TYPE=Release
MSBuild jsonable_unittest.vcxproj /p:Configuration=Release /p:Platform=x64 /m /v:minimal
echo ===ALL TESTS===
Release\jsonable_unittest.exe
