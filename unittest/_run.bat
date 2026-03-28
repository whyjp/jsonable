@echo off
cd /d "%~dp0"
set VS_PATH=C:\Program Files\Microsoft Visual Studio\18\Insiders
call "%VS_PATH%\VC\Auxiliary\Build\vcvarsall.bat" x64
if not exist build_rapidjson mkdir build_rapidjson
cd build_rapidjson
cmake .. -DCMAKE_BUILD_TYPE=Release
MSBuild jsonable_unittest.vcxproj /p:Configuration=Release /p:Platform=x64 /m /v:minimal
echo ===BENCH START===
Release\jsonable_unittest.exe --gtest_filter=BenchmarkTest.*
echo ===BENCH END===
