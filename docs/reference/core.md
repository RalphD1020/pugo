# C++ core

See also: [toolchain ADR](../architecture/decisions/0001-toolchain.md), [testing](./testing.md), [tooling](./tooling.md), [invariants](../../spec/invariants.md#core-001)

`@pugo/core` (`core/`) is the portable deterministic kernel: plain C++20 that builds for native targets and for WebAssembly from the same sources. It owns every gameplay outcome as the work packages add them; Godot only presents its committed state.

## Layout

```text
core/
├── CMakeLists.txt        one library (pugo_core) + one test runner (pugo_core_tests)
├── CMakePresets.json     native | coverage | wasm  →  core/build/<preset>/
├── include/pugo/core/    public headers
├── src/                  product sources (coverage inventory)
├── tests/                harness, suites, canonical fixtures, runner
└── scripts/              toolchain resolution, task runner, lint, coverage gate
```

## Rules (CORE-001, DET-001)

- No host clock, randomness, threads, filesystem, console or environment access in `src/` or `include/`; no Godot or provider headers; no fast-math or floating-point pragmas. `core/scripts/lint.mjs` enforces this.
- Every build uses `-ffp-contract=off -fno-fast-math`, C++20 without extensions, and `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror`.
- The test runner prints one `DIGEST <fixture> <sha256>` line per canonical fixture. `pnpm test` runs the native Debug build and the Wasm Release build and fails unless the two reports are byte-identical.

## Tasks

All run from the root through Turbo, or directly with `pnpm --filter @pugo/core <task>`:

| Task                                        | What it runs                                                                                                                                                                                       |
| ------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `lint`                                      | `core/scripts/lint.mjs` (CORE-001 policy), then `clang-tidy` over `src/` and `tests/` with every check family and warnings as errors (`core/.clang-tidy` records the four disabled checks and why) |
| `check`                                     | `toolchain` → `lint` → `format:check` → `typecheck` → `test:tooling`: the package's ordered static gate                                                                                            |
| `cpp:toolchain` / `cpp:policy` / `cpp:tidy` | atomic steps: print the resolved toolchain versions, run only the policy scan, run only `clang-tidy`                                                                                               |
| `format` / `format:check`                   | `clang-format` over `src/`, `include/`, `tests/` (`core/.clang-format`)                                                                                                                            |
| `typecheck`                                 | configure + compile the `native` preset                                                                                                                                                            |
| `test`                                      | native and Wasm suites, then the DET-001 digest comparison                                                                                                                                         |
| `test:coverage`                             | `coverage` preset → `llvm-profdata` → `llvm-cov export`; every product file at 100% lines, functions, regions and branches (`core/coverage/coverage-summary.json`)                                 |
| `test:tooling`                              | proves the coverage gate refuses incomplete reports                                                                                                                                                |

## Current contents

`pugo::core::sha256` (FIPS 180-4) and `to_hex`: the identity hash for canonical physical, project and fixture digests. Tests compare against the NIST examples and digests produced by an independent implementation (OpenSSL).

## Adding a source

Write the failing suite in `core/tests/`, register it in `core/tests/main.cpp`, add the source to `pugo_core` in `core/CMakeLists.txt`, then make it pass. The coverage gate picks up every `.cpp` under `core/src/` automatically and fails if one is missing from the report.
