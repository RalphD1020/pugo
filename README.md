# Pugo

A cozy machine builder for the browser (Godot) with a Next.js gateway site. Arrange little toy-like pieces on a grid, connect them, and watch a little egg or marble set your machine in motion.

## Authority

```text
spec/     normative contracts     WHAT MUST BE TRUE
code      executable implementation
docs/     durable explanation     HOW THE SYSTEM WORKS
.impl/    local working memory    WHAT WE INTEND TO BUILD (gitignored)
```

Conflict: **spec > code > docs > .impl**. Code that violates spec is defective. Docs that contradict code are stale. Committed markdown MUST NOT reference `.impl/` (DOCS-001); durable facts are promoted from plans into `docs/`, `spec/` or `examples/` when a work package is accepted.

## Doc index

| Surface                  | Role                                         |
| ------------------------ | -------------------------------------------- |
| [README.md](./README.md) | Universal guidelines + commands (this file)  |
| [docs/](./docs/)         | Durable system explanation                   |
| [spec/](./spec/)         | Implementation-independent contracts         |
| [examples/](./examples/) | Consumer proofs                              |
| [AGENTS.md](./AGENTS.md) | Agent navigation                             |
| `.impl/` (local only)    | LLM implementation plans — **not committed** |

Start with [docs/architecture/monorepo.md](./docs/architecture/monorepo.md), [spec/invariants.md](./spec/invariants.md), and the concept index [docs/concepts/game.md](./docs/concepts/game.md).

## Architecture in one screen

```text
core/                   deterministic C++20 kernel: physics, Project, Session  CORE-001, DET-001, SIM-001
game/native             thin GDExtension bridge over core/src                  BRIDGE-001
game/src/app            screens: home, play (the active run), lessons          RUN-001, EDIT-001
game/src/domain         library, active run, lessons, feedback routing         ISOLATION-001
game/src/presentation   read-only projection: theme, board, Pugo, cues         ART-001, UX-001
game/src/main           exported entry scene
game/assets/sprites     Pugo, egg, marble — the only raster art                ART-001
apps/web                gateway site; serves the staged export at /play         WEB-004, WEB-005
```

- One deterministic simulation (the portable C++20 core in `core/`, built for native and Wasm with identical digests, DET-001) owns every outcome; Godot presents committed state and never decides gameplay.
- Machine time is simulated ticks only. The host clock never enters machine logic.
- Soft miniature-toy game art; one palette across game and site, tested for contrast ([docs/concepts/ux.md](./docs/concepts/ux.md)).
- Build order: game functionality, then lessons one at a time, then hosted services. Hosted services stay stubbed until the local end-to-end gate passes.
- One game, one account, one simulation core, one Project format. A Pugo account and its creations belong to Pugo, not to whichever store distributes the game.

## Priority order

Reliability → security → performance → user experience → cost.

## Stack

- TypeScript (strict), pnpm workspaces, Turborepo
- `@pugo/web` — Next.js App Router gateway site
- `@pugo/core` — C++20, CMake presets (native / coverage / wasm), clang 23, Emscripten 4.0.20 ([ADR 0001](./docs/architecture/decisions/0001-toolchain.md))
- `@pugo/game` — Godot **4.7.2-stable** (Compatibility renderer, single-threaded Web export)
- **100%** per-file coverage: Vitest on `@pugo/web` `src`, `llvm-cov` on `@pugo/core` `src`

**Build once:** one Godot source → one Web artifact (`dist/game/web/`) → many hosts. `pnpm game:stage:web` copies it into `apps/web/public/game/` so `/play` serves the game from our own origin; the same bytes are the itch.io upload.

## Topology

```text
pugo/
├── apps/web/          @pugo/web
├── core/              @pugo/core   C++20 deterministic core
├── game/              @pugo/game   Godot 4.7
├── packages/          future shared packages
├── docs/ spec/ examples/ scripts/
└── dist/              generated (gitignored)
    └── game/web/      canonical Godot Web export (`pnpm game:export:web`)
```

## Commands

```bash
pnpm install
pnpm dev               # Turbo: Next.js :3000 + Godot Web serve :8060
pnpm dev:web           # Next.js only
pnpm build             # artifacts (Next.js production build); writes .reports/build
pnpm game:import       # Godot import scan
pnpm game:export:web   # clean-room dist/game/web/ then --export-release Web
pnpm game:stage:web    # copy that export into apps/web/public/game/ for /play
pnpm build:static      # Next.js static export
pnpm lint              # ESLint + game source policy (not Godot import)
pnpm typecheck         # tsc + GDScript load
pnpm test              # Vitest 100% + manifest check + Godot harness + manifest
pnpm test:tooling      # Godot fail-fixture gate
pnpm check             # import + lint + format + typecheck + docs/arch + integrity/security + tooling
pnpm verify            # check then test then build
pnpm format
pnpm format:check
pnpm docs:check
pnpm arch:check
pnpm integrity:check
pnpm security:check
pnpm pre-commit        # all pre-commit hooks on all files
pnpm kill              # recovery: free :3000 / :3001 / :8060
pnpm clean             # remove generated output (lockfile kept)
pnpm reinstall         # clean + node_modules + frozen install
```

Godot 4.7.2-stable is resolved from `GODOT_BIN` or `godot` on PATH. Root `dev` / `lint` / `typecheck` / `test` call Turbo; `check` / `build` / `verify` are sequential report runners. Additional packages join by exposing those script names. Never add a no-op script to satisfy Turbo.

## Coverage

Every authored production source must stay at 100% statements, branches, functions and lines per file. Do not maintain coverage through ignore/exclude/expect/disable or meaningless execution-only tests. `@pugo/web` is measured by Vitest. `@pugo/core` is measured by clang source-based coverage (`llvm-cov`, lines, functions, regions and branches). `@pugo/game` is held to a structural manifest until a measured GDScript collector is proven (W00); an unmeasurable layer is a blocker, not an exemption.

When 100% coverage exposes an uncovered branch: (1) test reachable behavior, (2) test the authoritative failure boundary, or (3) delete unreachable code. Do not rewrite conditionals solely to change instrumentation.

## Git

The human commits. Agents never commit unless explicitly asked in the current request (GIT-001).
