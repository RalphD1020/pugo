# Testing

See also: [tooling](./tooling.md), [Godot conventions](./godot.md), [invariants](../../spec/invariants.md#coverage-001)

## Loop (TDD-001)

Write a failing observable test with an independent expected value, watch it fail for the intended reason, implement the smallest change, go green, refactor, then run the related gates. Never adjust an expectation to make a regression disappear.

## Web (`@pugo/web`)

- Vitest + Testing Library under jsdom; tests sit beside the code as `*.test.ts(x)`.
- `pnpm test` runs `vitest run --coverage` with **100% per-file** thresholds for statements, branches, functions and lines (COVERAGE-001), then `apps/web/scripts/check-coverage-manifest.mjs`, which fails when an in-scope file is missing from the report, when scope shrinks below its floor, or when TypeScript escapes `src/`.
- Cross-boundary contracts no compiler reads are tests: contrast and palette parity (`apps/web/src/app/theme.test.ts`) and the mascot copy (`apps/web/src/app/brand.test.ts`).

## Core (`@pugo/core`)

- Suites live in `core/tests/` on a small harness (`core/tests/harness.hpp`): each case records assertions, a zero-assertion case fails, and the runner prints one `PUGO_RESULT {…}` line. Expected values come from independent sources (published vectors, a separate implementation, analytic results), never from the code under test.
- `pnpm test` runs the native and Wasm builds and compares their `DIGEST` reports byte for byte (DET-001).
- `pnpm test` also runs `test:coverage`: clang source-based coverage over `core/src`, gated by `core/scripts/coverage-gate.mjs` at 100% lines, functions, regions and branches per file. A missing file, empty or malformed report, or a zero-denominator source fails. `pnpm test:tooling` proves the gate against those failing shapes.

## Game (`@pugo/game`)

- Suites extend `TestCase` (`game/tests/harness/test_case.gd`); cases are `test_*` methods, may be coroutines, and each must record at least one assertion.
- Every suite is registered in `game/tests/suite_manifest.json`. The headless runner (`game/tests/harness/run_headless.tscn`) runs them with `--fixed-fps 60`, fails a suite that leaks orphan nodes, and prints one `PUGO_RESULT {…}` line. `PUGO_SUITE=NAME[,NAME]` narrows a run.
- The Node wrapper treats any engine `ERROR:`/`SCRIPT ERROR`/`WARNING:` as a failure even if the harness printed PASS (TEST-TRUTH-001). `pnpm test:tooling` proves this against two real fail fixtures.
- `game/scripts/check-coverage-manifest.mjs` is the structural COVERAGE-001 gate until a measured GDScript collector is proven: every `class_name` in `src/` is referenced by a test, every `test_*.gd` is registered, and scope cannot shrink below its floor.

## Writing a game suite

```gdscript
extends TestCase


func _init() -> void:
	suite_name = "SPRITES"


func test_unregistered_paths_are_refused() -> void:
	assert_eq(PugoSprites.texture("res://icon.svg"), null, "an unregistered path is not a sprite")
```

Then add `{ "name": "SPRITES", "path": "res://tests/presentation/test_sprites.gd" }` to the manifest.
