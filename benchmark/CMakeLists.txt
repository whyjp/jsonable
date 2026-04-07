# Jsonable Benchmark Suite - Dual Backend Build
cmake_minimum_required(VERSION 3.16)
project(JsonableBenchmark)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Common source
set(BENCH_SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/BenchmarkMain.cpp)

# ── RapidJSON benchmark executable ──
add_executable(bench_rapidjson ${BENCH_SOURCE})
target_include_directories(bench_rapidjson PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/..
    ${CMAKE_CURRENT_SOURCE_DIR}/../rapidjson/include
)
target_compile_definitions(bench_rapidjson PRIVATE NDEBUG)

# ── yyjson benchmark executable ──
add_executable(bench_yyjson
    ${BENCH_SOURCE}
    ${CMAKE_CURRENT_SOURCE_DIR}/../yyjson/yyjson.c
)
target_include_directories(bench_yyjson PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)
target_compile_definitions(bench_yyjson PRIVATE JSONABLE_BACKEND_YYJSON NDEBUG)

# ── Platform-specific compiler settings ──
if(MSVC)
    foreach(target bench_rapidjson bench_yyjson)
        target_compile_options(${target} PRIVATE
            /O2 /MP /W4 /permissive- /utf-8 /WX-
            /wd4100 /wd4996
        )
        target_compile_definitions(${target} PRIVATE
            _CRT_SECURE_NO_WARNINGS
            NOMINMAX
            WIN32_LEAN_AND_MEAN
        )
    endforeach()
else()
    foreach(target bench_rapidjson bench_yyjson)
        target_compile_options(${target} PRIVATE
            -O2 -Wall -Wextra -Wpedantic -Wno-unused-parameter
        )
    endforeach()
endif()
