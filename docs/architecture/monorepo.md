# Monorepo

See also: [tooling](../reference/tooling.md), [core](../reference/core.md), [invariants](../../spec/invariants.md), [local development](../guides/local-dev.md)

Pugo is a pnpm workspace orchestrated by Turborepo. Three packages live side by side and never own each other (MONO-001):

```text
pugo/
├── apps/web/      @pugo/web    Next.js App Router gateway site; serves the Web export at /play
├── core/          @pugo/core   C++20 deterministic core (CMake presets: native, coverage, wasm)
├── game/          @pugo/game   Godot 4.7 project (Compatibility renderer)
├── packages/      future shared TypeScript packages (contracts, generated bindings)
├── docs/ spec/ examples/       committed, LLM-facing truth
├── scripts/       root report runners and policy checks (Node, no dependencies)
└── dist/          generated, gitignored
    └── game/web/  canonical Godot Web export
```

## Planned surfaces

The system design adds these as their work packages begin; each arrives with its own tests and joins the Turbo task names below rather than adding a root special case:

| Surface               | Purpose                                                               | Arrives |
| --------------------- | --------------------------------------------------------------------- | ------- |
| Godot ↔ core bridge   | Thin versioned command/snapshot bridge (static module or GDExtension) | W01     |
| `catalog/`            | Versioned Part/Component definitions, recipes, fixture manifests      | W02–W05 |
| `packages/contracts/` | JSON Schema / OpenAPI and generated TypeScript / C++ bindings         | W02     |
| `fixtures/`           | Independent oracle, PERFT/divide and replay vectors                   | W02     |
| `supabase/`, `infra/` | Migrations, policies, PostHog configuration-as-code                   | W07–W08 |

The core never imports Godot, presentation, networking, storage providers or a wall clock (CORE-001). Godot presents committed state and never decides gameplay outcomes.

## Task contract

Every package exposes the same task names. The root runs them through Turbo and never names a package (MONO-002):

| Root command        | What runs     | Web                                        | Core (C++)                                            | Game                                                     |
| ------------------- | ------------- | ------------------------------------------ | ----------------------------------------------------- | -------------------------------------------------------- |
| `pnpm lint`         | static policy | ESLint, `--max-warnings=0`                 | CORE-001 policy scan + `clang-tidy`                   | `game/scripts/lint.mjs` (source policy, no Godot import) |
| `pnpm format:check` | formatting    | Prettier                                   | `clang-format --dry-run --Werror`                     | (Godot files excluded)                                   |
| `pnpm typecheck`    | parse / load  | `tsc --noEmit`                             | CMake configure + compile (`native` preset)           | Godot import + load every script                         |
| `pnpm test`         | behavior      | Vitest + 100% per-file coverage + manifest | native + Wasm suites, DET-001 parity, 100% `llvm-cov` | Godot headless harness + coverage manifest               |
| `pnpm test:tooling` | gate proofs   | —                                          | coverage gate refuses incomplete reports              | fail fixtures cannot pass                                |
| `pnpm dev`          | local loop    | `next dev` on :3000                        | —                                                     | static serve of `dist/game/web/` on :8060                |
| `pnpm build`        | artifacts     | `next build`                               | —                                                     | (Web export is `pnpm game:export:web`)                   |

`pnpm check`, `pnpm build` and `pnpm verify` are sequential report runners in `scripts/` that write `.reports/<name>/latest.{json,md}`.

## Dependency direction

```text
apps/web  ──serves bytes of──▶  dist/game/web  ◀──exports──  game  ◀──(W01 bridge)──  core
```

Next.js reads the staged export only as static files. Godot sources never appear under `apps/web`; no package depends on another as a JS dependency. `scripts/check-architecture.mjs` enforces the topology on every `pnpm check`.
