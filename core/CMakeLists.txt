cmake_minimum_required(VERSION 3.28)

# Pugo portable deterministic core (C++20). One source, three builds:
# native (clang, MSVC ABI on Windows), coverage (clang source-based), wasm
# (Emscripten). Toolchain pins: docs/architecture/decisions/0001-toolchain.md
project(pugo_core VERSION 0.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# No C++20 modules: skip dependency scanning (Emscripten's scanner fails on Windows).
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

option(PUGO_COVERAGE "Instrument with clang source-based coverage" OFF)

# DET-001: no fused multiply-add contraction and no fast-math anywhere, so
# native and Wasm evaluate the same arithmetic.
add_compile_options(-ffp-contract=off -fno-fast-math)

if(PUGO_COVERAGE)
  add_compile_options(-fprofile-instr-generate -fcoverage-mapping)
  add_link_options(-fprofile-instr-generate)
endif()

set(PUGO_WARNINGS -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror)

add_library(pugo_core STATIC src/sha256.cpp)
target_include_directories(pugo_core PUBLIC include)
target_compile_options(pugo_core PRIVATE ${PUGO_WARNINGS})

add_executable(pugo_core_tests tests/main.cpp tests/test_sha256.cpp)
target_link_libraries(pugo_core_tests PRIVATE pugo_core)
target_compile_options(pugo_core_tests PRIVATE ${PUGO_WARNINGS})

if(EMSCRIPTEN)
  target_link_options(pugo_core_tests PRIVATE -sENVIRONMENT=node -sEXIT_RUNTIME=1)
endif()
