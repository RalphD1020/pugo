# AI Agent Instructions — Pugo

> Humans own software. AI proposes; CI enforces.

## Where truth lives

| Need                     | Read                                      |
| ------------------------ | ----------------------------------------- |
| Universal guidelines     | [README.md](./README.md)                  |
| Durable explanation      | [docs/](./docs/)                          |
| Normative contracts      | [spec/](./spec/)                          |
| Consumer proofs          | [examples/](./examples/)                  |
| Local plans (gitignored) | `.impl/` (never link from committed docs) |

```text
spec > code > docs > .impl
```

If code violates spec, the implementation is defective unless the spec has been superseded.

## Laws

0. Inspect `docs/` and `spec/` before implementing. Read `.impl/INDEX.md` when available; the MVP-0 plan there owns sequence and scope (W00 → W11).
1. `.impl/` is temporary working memory. Promote durable facts to `docs/`, `spec/`, or `examples/` when a work package is accepted.
2. Committed markdown must not reference `.impl/` (DOCS-001).
3. COVERAGE-001: 100% line/function/branch/statement coverage per file on all authored production sources (TypeScript: `perFile: true`). GDScript: structural manifest until a real collector is proven. Do not weaken thresholds or use ignore/exclude/expect/disable. TDD-001: failing test first, independent expected values. TEST-TRUTH-001: no release `assert()`, zero-assertion cases fail. ZERO-TOLERANCE-001: zero `@warning_ignore`; Godot warnings are errors.
4. Use root commands (`pnpm check`, `pnpm test`, `pnpm lint`, `pnpm typecheck`) for validation.
5. Package task names are the monorepo abstraction. Do not hardcode root scripts to `@pugo/web` or `@pugo/game` (MONO-002).
6. `apps/web` and `game` are siblings. Next.js must not own the Godot runtime. Do not put `.gd`, `.tscn`, `.tres`, or `project.godot` under `apps/web` (MONO-001).
7. Never add a no-op package script merely to satisfy Turbo.
8. GIT-001. Agents MUST NOT create commits unless the user explicitly instructs it in the current request.

## Pugo game work

- Concept index: [docs/concepts/game.md](./docs/concepts/game.md). Vocabulary: Device (never Invention), Part, Component, Assembly, Project, Toolkit.
- One deterministic simulation owns every outcome: the C++20 core in `core/` ([docs/reference/core.md](./docs/reference/core.md)). It never imports Godot, presentation, networking, storage providers or a wall clock (CORE-001), and native and Wasm digests must match (DET-001). Toolchain pins: [ADR 0001](./docs/architecture/decisions/0001-toolchain.md). Godot presents committed state and never decides gameplay; Godot physics/navigation never authorize outcomes.
- Machine time is simulated ticks only; host time only requests steps. No OS clock in machine logic.
- Input enters the simulation as admitted commands at a tick; presentation is read-only; hover/selection never change the physical digest.
- Art (ART-001): Pugo, egg and marble PNGs are the only authored illustrations, reached through `PugoSprites`. Everything else is procedural Godot geometry in the miniature-toy style. See [docs/reference/assets.md](./docs/reference/assets.md).
- UX (UX-001): game art is a soft stylized miniature-toy world (A Monster's Expedition primary reference; cosmetic depth never moves collision geometry; teal only for padded surfaces); one palette from `PugoPalette` / `globals.css` (eggshell, golden orange, teal, charcoal), 44 px primary targets, sentence case, color never alone, calm motion, no shake or confetti. Pugo's look is its own, not Riposte's. See [docs/concepts/ux.md](./docs/concepts/ux.md).
- Godot **4.7.2-stable**, Compatibility renderer (WEB-001), single-threaded Web export (WEB-003). Conventions: [docs/reference/godot.md](./docs/reference/godot.md).
- Web: every Play links to `/play`; only `runtimeConfig.ts` reads `NEXT_PUBLIC_*`; Discord/Patreon are "Coming later" stubs until real URLs exist (WEB-005, WEB-006). See [docs/concepts/web.md](./docs/concepts/web.md).
- Implementation order: game functionality first, then lessons one at a time, then the local end-to-end gate, then hosted services. Until that gate is accepted, every hosted service (accounts, cloud saves, verification, analytics, payments) is a typed port with a local stub adapter. Do not add provider SDKs, credentials or network calls.
- Manual and automatic inputs drive the same simulation operation. An accepted input is never silently dropped, and a full buffer never fabricates an outcome.
- Platform continuity: Pugo owns player identity, not the distribution channel. A permanent internal account ID owns all player data, and provider identities (Clerk now, a verified Steam identity later) only map to it. Every client (itch.io, first-party Play, future native) uses one versioned application API and one save format.

## Commands

```bash
pnpm check
pnpm test
pnpm verify
pnpm docs:check
pnpm arch:check
```

`lint` is static policy. `typecheck` is parse/load. `test` is behavior. `check` is the non-artifact static/load/tooling gate (Godot `--import` first; does not re-run behavior suites). `build` is artifacts only. `verify` is check then test then build. Command contract: [docs/reference/tooling.md](./docs/reference/tooling.md).
