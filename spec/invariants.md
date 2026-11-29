# Pugo invariants

Normative, implementation-independent contracts. Code that violates one of these is defective unless the invariant has been superseded here. Each heading is a stable anchor; code cites `spec/invariants.md#<id>`.

Gameplay contracts (canonical state algebra, deterministic mechanics, timing, catalog) are added here as each work package is accepted. Until then, this file holds the repository, web, art and quality contracts the scaffold already enforces.

## Authority and process

### DOCS-001

Truth order is **spec > code > docs > local plans**. Committed markdown (`README.md`, `AGENTS.md`, `docs/`, `spec/`, `examples/`, `game/README.md`) is the durable, LLM-facing record. Local implementation plans live in a gitignored working-memory folder; committed markdown MUST NOT link to or cite it. Durable facts are promoted from plans into `docs/`, `spec/` or `examples/` when a work package is accepted. Enforced by `scripts/docs-check.mjs`.

### GIT-001

Agents MUST NOT create commits unless the human explicitly asks in the current request. The human commits.

### TDD-001

Every behavior starts with a failing observable test whose expected result is independent of the production code, then the smallest implementation, then refactor. A plan or design document is never evidence that a test passes.

## Repository topology

### MONO-001

`apps/web` (Next.js) and `game` (Godot) are siblings. Next.js serves the Godot Web export and never owns the Godot runtime: no `.gd`, `.tscn`, `.tres` or `project.godot` under `apps/web`, and `@pugo/game` never depends on `@pugo/web`. Enforced by `scripts/check-architecture.mjs`.

### MONO-002

Package task names are the monorepo abstraction. Root `dev`, `lint`, `typecheck` and `test` run through Turbo and are never hardcoded to a package. A package never adds a no-op script merely to satisfy Turbo.

## Core

### CORE-001

The C++ core (`core/src`, `core/include`) is a pure deterministic kernel. It never reads a host clock, randomness, threads, the filesystem, the console or the environment, and never includes Godot, presentation or provider headers. Inputs arrive as explicit values; time is simulated ticks. Enforced by `core/scripts/lint.mjs`.

### DET-001

The same core sources, inputs and fixtures produce byte-identical canonical digests on every target. Builds forbid fast-math and floating-point contraction. `pnpm test` fails unless the native and WebAssembly builds print identical digest reports.

## Web

### WEB-001

The game uses the Godot Compatibility renderer on every target (desktop and mobile browsers included). Forward+ and Mobile renderers are not used.

### WEB-003

The Web export is single-threaded (`variant/thread_support=false`): no `SharedArrayBuffer`, so no cross-origin isolation headers are required and the game runs inside a non-isolated itch.io iframe.

### WEB-004

Build once, serve everywhere: one Godot source produces one canonical Web artifact at `dist/game/web/` (`pnpm game:export:web`). `pnpm game:stage:web` copies it unchanged into `apps/web/public/game/` so `/play` serves it from our own origin; the same bytes are the itch.io upload. Staging fails closed on a missing or incomplete export.

### WEB-005

Play admission resolves a surface, in order: the staged export on this origin, the published itch.io page, the local Godot serve, else "not published". Components never branch on hostname or on itch; they receive a resolved destination from `apps/web/src/config/runtimeConfig.ts`.

### WEB-006

Community destinations are purpose-named (Discord = community, Patreon = support). An unconfigured destination renders an inert, announced "Coming later" stub; a URL is never invented. Configured destinations are https only and say that they open a new tab.

## Art and presentation

### ART-001

The only authored raster illustrations are the Pugo, egg and marble sprites registered in `game/src/presentation/sprites/pugo_sprites.gd` and recorded in `game/assets/sprites/sprites.json`. Every other gameplay visual is procedural Godot geometry (Polygon2D / CanvasItem). Presentation reads committed state and never decides gameplay outcomes; sprite bounds never define collision or physical size. Enforced by `game/scripts/lint.mjs`.

### UX-001

One palette is shared by the game (`PugoPalette`) and the site (`apps/web/src/app/globals.css`): eggshell canvas, golden-orange mechanism, teal protection, charcoal ink. In the game world teal marks padded contact surfaces only. Text pairs reach 4.5:1 and essential boundaries 3:1; color never carries meaning alone; primary touch targets are at least 44×44 CSS px; titles are sentence case. Enforced by `apps/web/src/app/theme.test.ts` and `game/tests/presentation/test_palette.gd`.

## Quality

### COVERAGE-001

Every authored production source file reports 100% line, function, branch and statement coverage per file, with no ignore, exclude, expect or disable pragmas and no lowered thresholds. TypeScript is measured by Vitest (`perFile: true`). C++ is measured by clang source-based coverage (`llvm-cov`): every `core/src` file at 100% lines, functions, regions and branches as integer counts. GDScript is held to a structural manifest (every `class_name` referenced by a test, every suite registered) until a real collector is proven; an unmeasurable layer is a blocker, not an exemption.

### TEST-TRUTH-001

Every behavioral test asserts its fixture, the perturbation, the production call and the contract. A case with zero assertions fails its suite. Release code never uses `assert()`. Engine errors outrank a self-reported PASS: a harness run that prints `PASS` after a `SCRIPT ERROR` is a failure.

### ZERO-TOLERANCE-001

Godot default warnings are errors (`project.godot` sets every GDScript warning to error). `@warning_ignore` is never used; the warning is fixed instead.
