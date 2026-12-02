# Testing

See also: [tooling](./tooling.md), [Godot conventions](./godot.md), [invariants](../../spec/invariants.md#coverage-001)

## Loop (TDD-001)

Specify the approved behavior, derive the expected value independently, write a failing observable test and watch it fail for the intended reason, implement the smallest conventional change, go green, refactor without changing behavior, run the related gates, and update the owning docs. Never adjust an expectation to make a regression disappear.

- No artificial coverage: no meaningless calls, empty assertions, test-only production branches or impossible internal states. Defensive paths are reached by legitimate fault injection at an external boundary.
- When a test changes, say why: the requirement changed, the implementation changed with the same contract, an obsolete detail became a contract assertion, the physics oracle was corrected, presentation changed (gameplay assertions kept), or a duplicate was consolidated.
- Formatting and behavior-preserving refactors must reproduce the canonical digests, native/Wasm parity, test counts and coverage exactly.
- Coverage is reported per measure with its denominator. Line, branch and region coverage show what ran; they do not prove the physics is right, so independent analytic references, composition, property, replay and parity tests stay required.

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
- `test` builds the native bridge first (`game/scripts/native.mjs build`), so every suite runs against the real core. `NATIVE-BRIDGE` proves the bridge reproduces the core's canonical digest and refuses unknown kinds. `DOMAIN` covers the library, active run, lessons and feedback routing. `APP` drives real screens through whole flows: every screen fills the window, a new world counts presses, construction needs a pause, and L01 completes from a real tap and a real journey, then is kept.
- Functional tests assert behavior and layout facts (sizes, visible text), not pixels. To look at the real screens, run Godot windowed with `--write-movie <dir>/f.png --fixed-fps 60 --quit-after <frames>`, or with a probe script kept outside `game/` (`--script <absolute path>`) that saves `get_texture().get_image()`. Never commit probes or frames.
- `game/scripts/check-coverage-manifest.mjs` is the structural COVERAGE-001 gate until a measured GDScript collector is proven: every `class_name` in `src/` is referenced by a test, every `test_*.gd` is registered, and scope cannot shrink below its floor.

### Bridge coverage

The game package's `test` ends with bridge coverage after its behavioral suites. It builds the instrumented `windows-coverage` bridge, runs the real Godot suites against it, and gates every `game/native/src/*.cpp` file at 100% lines, functions, regions and branches with the core's gate ([COVERAGE-001](../../spec/invariants.md#coverage-001)). Bridge headers hold only declarations and the godot-cpp `GDCLASS` expansion (third-party generated code). The run fails if a header ever gains a first-party function body. The debug library is restored afterwards.

### Measured GDScript coverage: blocked

No qualified collector exists for Godot 4.7.2 ([COVERAGE-001](../../spec/invariants.md#coverage-001)), so measured GDScript coverage is **blocked** and `pnpm verify` cannot pass. The behavioral suites still gate `pnpm test`.

- **gd-tools 0.10** cannot instrument five scripts under warnings-as-errors.
- **Nano Coverage** is an alpha that must be built from source.
- **Godot Code Coverage** targets Godot 3.5.
- **gdUnit4 Coverage (gdcov)** qualified on our calibration fixture in `count_hits` mode. However, its binaries are proprietary and licensed "for use with this plugin only", its trial stops at 20 files, it is built from Godot 4.7.0, and no supported full-project use is offered. It is therefore not used by any gate.

The last diagnostic run measured 14 of 24 scripts at 100%: lines 88.8%, functions 93.4%, branch arms 77.1%. Those numbers only guide where tests are missing. `pnpm --filter @pugo/game coverage:gdscript` remains an unsupported manual diagnostic. The measurement resumes when a supported unrestricted collector passes `tests/harness/coverage_calibration.gd`.

## Writing a game suite

```gdscript
extends TestCase


func _init() -> void:
	suite_name = "SPRITES"


func test_unregistered_paths_are_refused() -> void:
	assert_eq(PugoSprites.texture("res://icon.svg"), null, "an unregistered path is not a sprite")
```

Then add `{ "name": "SPRITES", "path": "res://tests/presentation/test_sprites.gd" }` to the manifest.
