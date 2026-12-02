cmake_minimum_required(VERSION 3.28)

# Thin GDExtension bridge between Godot and the portable core (W01). Godot-side
# conversions only: every rule lives in core/. godot-cpp is pinned and fetched
# by game/scripts/native.mjs (never an arbitrary upstream revision).
#
# See also: docs/reference/godot.md (Native bridge), core/CMakeLists.txt

# Emscripten side modules: godot-cpp's documented code injection, loaded
# after the toolchain, enables SHARED libraries (-sSIDE_MODULE=1).
set(CMAKE_PROJECT_pugo_native_INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}/godot-cpp/cmake/emsdkHack.cmake")
project(pugo_native LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(PUGO_GAME_BIN "${CMAKE_CURRENT_SOURCE_DIR}/../bin" CACHE PATH "Where Godot loads the library from")
option(PUGO_NATIVE_COVERAGE "Instrument the bridge with clang source-based coverage" OFF)

# Single-threaded everywhere: the web export is nothreads (WEB-003) and the
# simulation is deterministic and single-threaded by contract.
set(GODOTCPP_THREADS OFF CACHE BOOL "" FORCE)
# Third-party headers are system headers: our sources keep warnings-as-errors.
set(GODOTCPP_SYSTEM_HEADERS ON CACHE BOOL "" FORCE)
add_subdirectory(godot-cpp EXCLUDE_FROM_ALL)
add_subdirectory(../../core core EXCLUDE_FROM_ALL)

add_library(pugo_native SHARED
  src/convert.cpp
  src/pugo_ledger.cpp
  src/pugo_lesson.cpp
  src/pugo_project.cpp
  src/pugo_session.cpp
  src/register_types.cpp
)
target_link_libraries(pugo_native PRIVATE godot::cpp pugo_core)
if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
  # /W4 is clang's -Wall -Wextra under clang-cl; the rest match the core.
  target_compile_options(pugo_native PRIVATE /clang:-ffp-contract=off /clang:-fno-fast-math
    /W4 /WX -Wpedantic -Wconversion -Wsign-conversion -Wshadow)
else()
  target_compile_options(pugo_native PRIVATE -ffp-contract=off -fno-fast-math
    -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror)
endif()

if(PUGO_NATIVE_COVERAGE)
  target_compile_options(pugo_native PRIVATE /clang:-fprofile-instr-generate /clang:-fcoverage-mapping)
endif()

# Godot resolves libraries by platform, target and architecture tags
# (game/pugo_native.gdextension).
get_target_property(PUGO_GODOTCPP_SUFFIX godot-cpp GODOTCPP_SUFFIX)
set_target_properties(pugo_native PROPERTIES
  OUTPUT_NAME "pugo_native${PUGO_GODOTCPP_SUFFIX}"
  PREFIX ""
  LIBRARY_OUTPUT_DIRECTORY "${PUGO_GAME_BIN}"
  RUNTIME_OUTPUT_DIRECTORY "${PUGO_GAME_BIN}"
)
if(EMSCRIPTEN)
  set_target_properties(pugo_native PROPERTIES SUFFIX ".wasm")
endif()
