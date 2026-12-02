# ADR 0001 — Pinned toolchain

See also: [core](../../reference/core.md), [tooling](../../reference/tooling.md), [local development](../../guides/local-dev.md), [invariants](../../../spec/invariants.md#det-001)

Status: accepted (28 November 2026)

## Context

Pugo ships one deterministic C++20 core to native targets and to a single-threaded, non-isolated WebAssembly build inside Godot's Web export (WEB-003). Native and Wasm must produce identical canonical digests (DET-001), and the core must report exact per-file coverage (COVERAGE-001). Coverage profiles are only readable by the LLVM release that produced them, and a Wasm module that later links into Godot's Web template must match the Emscripten release the template was built with.

## Decision

| Tool                           | Pin                                                             | Why                                                                                                                           |
| ------------------------------ | --------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------- |
| Godot                          | 4.7.2-stable                                                    | authoritative runtime and export templates                                                                                    |
| Visual Studio 2026 Build Tools | 18.x, MSVC 14.52, Windows SDK 10.0.26100                        | Windows STL, SDK headers and import libraries for native builds                                                               |
| LLVM                           | 23.1.x (`clang++`, `llvm-profdata`, `llvm-cov`, `clang-format`) | one LLVM for compiling, profiling and formatting, so coverage profiles always match                                           |
| CMake                          | ≥ 3.28 (installed 4.4.4) with `CMakePresets.json`               | conventional cross-platform build description                                                                                 |
| Ninja                          | 1.13.x                                                          | fast single-config generator for every preset                                                                                 |
| Emscripten                     | 4.0.20 via emsdk                                                | the release Godot 4.7's official Web templates use; matching it keeps a later static-module/GDExtension bridge ABI-compatible |
| Node / pnpm                    | ≥ 20.9 / 10.18.2                                                | workspace and task runners                                                                                                    |

Native builds use `clang++` (GNU-style driver, MSVC ABI) rather than `clang-cl`, so the same flags (`-fprofile-instr-generate -fcoverage-mapping`, `-ffp-contract=off`) work for native, coverage and Wasm. The MSVC environment is loaded from `vcvars64.bat` located through `vswhere`, with the pinned toolset and SDK selected explicitly (`-vcvars_ver`), so no developer shell is needed. Version rows are **family pins** unless they name a patch: any MSVC 14.52.x build qualifies, the exact build is recorded by `pnpm doctor`, and a changed build must show DET-001 parity before it is relied on. Exact versions and download digests used by CI live in the root `toolchain.json`. Builds are C++20, no compiler extensions, warnings as errors, no fast-math and no floating-point contraction.

Windows install (winget, plus emsdk from git):

```powershell
winget install --id Microsoft.VisualStudio.BuildTools -e --override "--quiet --wait --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
winget install --id LLVM.LLVM -e        # then add C:\Program Files\LLVM\bin to PATH (or set LLVM_ROOT)
winget install --id Kitware.CMake -e
winget install --id Ninja-build.Ninja -e
git clone https://github.com/emscripten-core/emsdk.git; cd emsdk
.\emsdk.bat install 4.0.20; .\emsdk.bat activate 4.0.20   # then set EMSDK to this folder
```

`core/scripts/toolchain.mjs` fails closed with these instructions when a tool is missing or its version does not match.

## Consequences

- Upgrading LLVM or Emscripten is a deliberate change to this ADR, the version constants in `core/scripts/toolchain.mjs`, and a full `pnpm verify`.
- The Godot bridge (static module vs GDExtension) is decided in W01 against this pin; it is not part of this decision.
- macOS and Linux runners reuse the presets with their native clang; they are added with CI.
