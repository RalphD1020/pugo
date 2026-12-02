# C++ core

See also: [toolchain ADR](../architecture/decisions/0001-toolchain.md), [testing](./testing.md), [tooling](./tooling.md), [invariants](../../spec/invariants.md#core-001)

`@pugo/core` (`core/`) is the portable deterministic kernel: plain C++20 that builds for native targets and for WebAssembly from the same sources. It owns every gameplay outcome; Godot reaches it through the `pugo_native` GDExtension ([Godot conventions](./godot.md#native-bridge), BRIDGE-001) and only presents its committed state.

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
- Naming and formatting follow the Google C++ Style Guide (ENG-STYLE-001): `PascalCase` types and functions, `snake_case` variables, `snake_case_` private members, `kPascalCase` constants and enumerators, clang-format Google at 80 columns; files stay `.hpp` / `.cpp`. Typed results, no exceptions or RTTI, SI units with unit-bearing names, one owner per state ([engineering standards](./engineering.md#c-policy)).
- The test runner prints one `DIGEST <fixture> <sha256>` line per canonical fixture. `pnpm test` runs the native Debug build and the Wasm Release build and fails unless the two reports are byte-identical.

## Tasks

All run from the root through Turbo, or directly with `pnpm --filter @pugo/core <task>`:

| Task                                        | What it runs                                                                                                                                                                                       |
| ------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `lint`                                      | `core/scripts/lint.mjs` (CORE-001 policy), then `clang-tidy` over `src/` and `tests/` with every check family and warnings as errors (`core/.clang-tidy` records the four disabled checks and why) |
| `check`                                     | `toolchain` → `lint` → `format:check` → `typecheck` → `test:tooling`: the package's ordered static gate                                                                                            |
| `cpp:toolchain` / `cpp:policy` / `cpp:tidy` | atomic steps: print the resolved toolchain versions, run only the policy scan, run only `clang-tidy`                                                                                               |
| `format` / `format:check`                   | `clang-format` over `src/`, `include/`, `tests/` (root `.clang-format`, Google style)                                                                                                              |
| `typecheck`                                 | configure + compile the `native` preset                                                                                                                                                            |
| `test`                                      | native and Wasm suites, then the DET-001 digest comparison                                                                                                                                         |
| `test:coverage`                             | `coverage` preset → `llvm-profdata` → `llvm-cov export`; every product file at 100% lines, functions, regions and branches (`core/coverage/coverage-summary.json`)                                 |
| `test:tooling`                              | proves the coverage gate refuses incomplete reports                                                                                                                                                |

## Modules

Every header is in `core/include/pugo/core/`, with its source and suite beside it in `core/src/` and `core/tests/`.

| Header           | Owns                                                                                                                                                      |
| ---------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `sha256.hpp`     | FIPS 180-4 identity hash for canonical digests (tested against NIST vectors and OpenSSL)                                                                  |
| `codec.hpp`      | canonical little-endian `ByteWriter` / `ByteReader`; bounded counts, so a corrupt document fails instead of allocating                                    |
| `math.hpp`       | planar `Vec2` / `Rot` / `Transform` with only `+ - * /` and `sqrt`, plus deterministic `DetExp` / `DetSin`                                                |
| `catalog.hpp`    | released Part kinds (stable K IDs), material pair table, footprints, typed ports (`Event`, `Value`, `Power`, `Work`), housed Components and opening sides |
| `collision.hpp`  | convex hull plus radius shapes (the egg is its authored 16-point outline), SAT clipping                                                                   |
| `world.hpp`      | reduced rigid-body world: fixed substeps, sequential impulses, speculative contacts, rolling resistance, liquid lag, fracture by impact work and by pinch |
| `mechanics.hpp`  | ideal model library (MODEL-001): involute spur gears, gear-train reduction and loop classification, cycloidal cam, nonlinear pendulum, energy helpers     |
| `project.hpp`    | the canonical Project document and its transactional `Editor` (validate, apply, undo, redo, refuse while a run is active)                                 |
| `session.hpp`    | one running Project (SIM-001): tick pipeline, typed links, counters, reservoir, recovery, spills, statistics, checkpoint                                  |
| `run_ledger.hpp` | active-run time accounting (RUN-001)                                                                                                                      |
| `templates.hpp`  | the released starting Projects: Blank, Little Clicker, Little Journey, and the starter world                                                              |
| `lesson.hpp`     | the Lessons & Challenges engine (LESSON-001); L01 "Hello, Pugo!"                                                                                          |

## Project

A Project is a board with a construction ledge at the top (Pugo, the dropper, lives on it) and a floor line set by the catcher. `ProjectDocument` encodes to canonical bytes, and decoding re-encodes and compares, so only canonical documents load. Every change is an `Edit` checked by `Editor::Check` and applied by `Editor::Apply`; a refusal carries a `Reason` (out of bounds, overlap, dropper off the ledge, catcher too high, below the floor, protected, malformed, run active). The editor keeps the undo and redo history and refuses every edit while its run is active (EDIT-001).

## Session

`Session::Start` compiles a validated Project into a world and runtime state. Each `Step` runs one tick in a fixed order: admitted commands, link signals from the previous tick, droppers and counters, the physics substeps (fractures included), catcher acceptance, then spill expiry. The event buffer is bounded; overflow drops the oldest event and counts it (`DroppedEvents`), never silently. Manual input (`Submit`) and machine activations reach the same operations (INPUT-001). A counter indexes through a ratchet at most once every `kIndexTicks` (12 per second) and holds its pending activations in a bounded buffer. Machine activations draw indexing work from the linked reserve and wait while it is short, while manual activations never wait behind them.

The dropper cycles through `Holding`, `InFlight`, `Returning` (a catch, back after `T0` = 60 ticks) and `Recovering` (a crack, or a master payload at rest outside every catcher for `kTrapTicks`; distance-based delay, RECOVERY-001). On acceptance, the catcher's harvester captures `η · m · g · Δh` of the payload's actual descent and transfers it over `Harvest → Charge` Work links, shared by free capacity (ENERGY-001).

Simulation order is canonical and geometric (REDUCE-001): parts are compiled and stepped by anchor (row, column, kind), and links deliver in the order of their source and target parts. Renaming, regrouping or reordering a construction therefore never changes its outcome. Snapshots publish each part's committed values plus `rearm` (ticks until ready again) and `since_active` (ticks since it last operated) for presentation (MOTION-001). `Checkpoint` and `Restore` round-trip the full run state canonically; `Adopt` swaps in a Project edited while paused and keeps the run's progress. `stats` reports releases, journeys, fractures, harvested and delivered work and recovery time.

## Devices and Eggbucks

A Device carries a `DeviceFunction` (`None`, `Counter`, `Journey`); validation rejects a function its members cannot perform (DEVICE-001), and a Part belongs to at most one Device. The project schema stores the function after the label.

The session keeps the run's `Economy` ledger (`balance`, `earned`, `spent`, `refunded`) in its snapshot and checkpoint (ECON-001). When a counter commits an index step or a catcher accepts the master payload, `Earn` credits the Device whose function matches and whose members contain that part, and emits `EggbucksEarned` with the Device id and amount (`kCountReward`, `kCatchReward`). A part outside any matching Device earns nothing. In the same step, the Device's `DeviceStats` row counts the outcome and its Eggbucks as manual or automatic by the outcome's origin, so the per-Device split always reconciles with the ledger (STAT-001). The rows are carried across paused edits by Device id, stored in the checkpoint (version 5), and `Restore` rejects rows that claim more Eggbucks than were earned. The bridge exposes them as `PugoSession.device_stats()`. A dropper records who released its egg (`release_origin`); the accepted catch, its Journey Eggbuck and the Device statistics inherit that origin, while the catcher's signal to linked parts stays mechanical. The checkpoint (version 6) stores it, and `Restore` rejects a reservoir holding more than `kReservoirCapacity` (ENERGY-001). `Restore` rejects a ledger whose balance does not equal `earned + refunded − spent`. The bridge exposes the ledger as `PugoSession.economy()`.

## Mechanics

`mechanics.hpp` implements one ideal model per family (MODEL-001). For spur gears, the pitch diameter is `d = m·z`, the centre distance is `a = m(z1 + z2)/2` and the mesh ratio is `z2 / z1`. `ReduceTrain` classifies a gear loop as mobile, locked or disconnected and reduces a mobile train to one ratio and an equivalent inertia. The cam, pendulum and energy helpers follow their textbook forms. Tests compare each model with independently computed reference values.

## Runs

`RunLedger` turns eligible wall-clock time into a target tick (RUN-001): `Start`, `Pause` and `Resume` take host microseconds, only active intervals accrue, time moving backward is ignored, and `TargetTick(now)` is `floor(rate · active)`. The ledger is canonical bytes saved beside the checkpoint. The kernel never reads a clock; the host passes `now`.

## Lessons

A `Lesson` observes a session's committed events against its goals (LESSON-001). L01 "Hello, Pugo!" completes from a manual count on the counter plus one safe journey into the catcher, both observed from real events.

## Adding a source

Write the failing suite in `core/tests/`, register it in `core/tests/main.cpp`, add the source to `pugo_core` in `core/CMakeLists.txt`, then make it pass. The coverage gate picks up every `.cpp` under `core/src/` automatically and fails if one is missing from the report.
