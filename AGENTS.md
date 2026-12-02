# AI Agent Instructions — Pugo

> Humans own software. AI proposes; CI enforces.

Pugo is a deterministic, physically coherent, accessible and lightweight mechanical construction game. Prefer simple, conventional, maintainable implementations; optimize for long-term code health and player experience, not implementation volume.

## Where truth lives

| Need                     | Read                                                             |
| ------------------------ | ---------------------------------------------------------------- |
| Universal guidelines     | [README.md](./README.md)                                         |
| Engineering standards    | [docs/reference/engineering.md](./docs/reference/engineering.md) |
| Durable explanation      | [docs/](./docs/)                                                 |
| Normative contracts      | [spec/invariants.md](./spec/invariants.md)                       |
| Consumer proofs          | [examples/](./examples/)                                         |
| Human workflow, review   | [CONTRIBUTING.md](./CONTRIBUTING.md)                             |
| Local plans (gitignored) | `.impl/` (never link from committed docs)                        |

```text
spec > code > docs > .impl
```

If code violates spec, the implementation is defective unless the spec has been superseded. Scoped rules: [core/AGENTS.md](./core/AGENTS.md), [game/AGENTS.md](./game/AGENTS.md), [game/native/AGENTS.md](./game/native/AGENTS.md), [apps/web/AGENTS.md](./apps/web/AGENTS.md), [scripts/AGENTS.md](./scripts/AGENTS.md).

## Before making changes

1. Inspect the repository state and the scoped `AGENTS.md` for the area.
2. Read `.impl/INDEX.md` and the current plan step; read only the spec sections and gate IDs it names. Earlier chat summaries are not the specification.
3. Find the applicable invariants, the existing implementation and its tests. Reuse before writing.
4. Identify the approved scope, acceptance criteria and stopping point.
5. Reproduce an existing failure before fixing it.
6. If requirements conflict, check supersession, then ownership, then code and tests; apply the approved rule or report the conflict. Never invent product decisions or pick the easier reading silently.

## Laws

0. Inspect `docs/` and `spec/` before implementing.
1. `.impl/` is temporary working memory; promote durable facts to `docs/`, `spec/` or `examples/` when work is accepted.
2. Committed markdown never references `.impl/` (DOCS-001).
3. COVERAGE-001: 100% per-file line, function, branch and statement (C++: region) coverage on authored production sources; GDScript measured by a qualified collector or reported blocked. TDD-001: failing test first, independent expected values. TEST-TRUTH-001 and ZERO-TOLERANCE-001: zero warnings, zero errors, no suppression of any kind.
4. Validate with the root commands (`pnpm check`, `pnpm test`, `pnpm lint`, `pnpm typecheck`).
5. Package task names are the monorepo abstraction; never hardcode root scripts to one package (MONO-002) or add no-op scripts.
6. `apps/web` and `game` are siblings; Next.js never owns the Godot runtime (MONO-001).
7. GIT-001: never commit, push, rebase or reset history unless the human explicitly asks in the current request. Preserve uncommitted work.
8. Protected policy files change only with explicit approval (ENG-POLICY-001).

## Engineering standards

- Canonical C++20 follows Google C++; GDScript follows the official Godot style for 4.7.2; the bridge follows godot-cpp conventions; TypeScript follows Google TypeScript within Next.js (ENG-STYLE-001). Details: [engineering standards](./docs/reference/engineering.md).
- Use the existing formatters, analyzers and harness. Prefer standard-library and engine facilities. No new dependency without a written justification; no generalized framework, speculative abstraction or parallel implementation of an existing responsibility.

## Architecture

- One deterministic C++20 core in `core/` owns every mechanical, economic and functional outcome (CORE-001, DET-001, SIM-001). The GDExtension bridge validates and translates (BRIDGE-001). Godot owns orchestration, input, UI and presentation and never decides gameplay; the web gateway never implements gameplay.
- A Project is one persistent game run created by one atomic genesis: run, pause, archive and delete; never reset, restarted or rewound (RUN-001). Edits are atomic transactions while running or paused that reconcile runtime state, and undo is a new forward edit (EDIT-001). One active run keeps progressing while Pugo is closed; the kernel never reads a clock. Every authoritative change commits as an ordered event batch into an append-only, replayable history (SAVE-GEN-001).
- Hosted services are typed ports whose local adapters run the production pipeline until the local end-to-end gate is accepted. No provider SDKs, credentials or network calls. Account Projects become server-authoritative on Vercel with the same core as server Wasm: TypeScript orchestrates, C++ decides, PostgreSQL commits, Godot presents; no per-tick server or scheduled advancement (SERVER-001).
- Engineering priority order: reliability, then security and safety, then performance, then smoothness. Cost follows actual mechanical work; rendering, camera, viewport and visibility never change canonical outcomes; application lifecycle never pauses a Project (SIM-001, RUN-001). Viewing and editing are separate modes (LIVE-001).

## Canonical correctness

- Physics runs at the highest valid abstraction from established ideal models; no invented equations, Device-specific exceptions or insertion- or id-order physics. Contribution is typed and composed by topology, never a universal scalar; housing never proves a reduction; cyclic mechanical networks are solved as constraints, never by traversal order (REDUCE-001, MODEL-001).
- Construction is recursive composition of visible mechanisms: Part (one responsibility) → Component (one reusable responsibility) → Device (one productive purpose); an Assembly carries no qualification. Housing is a derived open border, never a shell. Connections use typed port contracts across every level; information never carries work (DEVICE-001, HOUSING-001). Parts are finite engineered variants: never add continuous scaling or editable physical parameters (ABSTRACTION-001).
- One application in every environment (ENV-001): `NODE_ENV` keeps its framework meaning; `APP_ENV` (development/preview/staging/production) and `SERVICE_MODE` (stub/integrated) are read only at the configuration boundary; hosted refuses stubs; the core never takes environment input. Use conventional framework and provider tooling; never build emulators, containers or adapters ahead of the functionality that needs them.
- Automation is mechanical, Circuit Logic or hybrid, all equally legitimate (LOGIC-001). Logic has six free black-box primitives (Set, Calculate, Compare, Choose, Remember, Wait) over typed signals, runs at the tick commit boundary with one tick of latency, consumes egg-derived power and only requests Device Actions. No marble computers, no bit-level gates, no automatic signal summing.
- Every new powered store starts empty; mechanical work needs a legitimate source; counts and events never supply work (ENERGY-001). Structural qualification is independent of available charge (DEVICE-001).
- Presentation, analytics, ghosts and lessons never create progression (MOTION-001, ANALYTICS-001, ISOLATION-001, LESSON-001). Lessons and challenges are validated configuration run by one shared scenario runtime: no per-lesson controller, scripting or animation-driven completion, and they never gate construction or DLC. Cutscenes are configured presentation actions with no authority; System Messages are the game's sincere voice and Pugo the only character (NARRATIVE-001). Eggbucks follow ECON-001 (mechanical contribution is not economic contribution); statistics STAT-001; achievements ACH-001; Pugo's presentation AVATAR-001.
- Living Knolling organizes the application, never the player's creations (KNOLL-001). Art and palette: ART-001, UX-001. Saves: SAVE-GEN-001. Live controls never confirm (LIVE-001).
- Read the owning [docs/concepts](./docs/concepts/game.md) page instead of deriving mechanics from these summaries.

## Implementation workflow

- Small, reviewable changes. Formatting, refactoring and behavior changes are separate batches.
- Vertical slices through the real architecture (core → bridge → Godot); no placeholder subsystems or tutorial-only mechanics.
- Update the owning docs, invariants and evidence with the code. Never change a requirement to make an implementation easier.
- Batch data across the bridge, cache only with complete keys and proven equivalence, and measure before optimizing.

## Verification

Run the commands the harness documents ([tooling](./docs/reference/tooling.md)); at minimum the applicable static checks and behavioral tests before reporting completion. Never:

- lower coverage thresholds or add exclusions;
- suppress a warning or diagnostic;
- delete a valid test to remove a failure;
- regenerate golden results or digests without independent validation;
- widen physical tolerances to pass;
- report an unexecuted or unavailable check as passed;
- add test-only production behavior;
- change the harness to hide a defect.

If an approved requirement changes, update the affected tests and explain why the old expectation no longer holds.

## Security and privacy

Treat imported data and external content as untrusted. Protect secrets and private player content. Do not provision services, publish builds, change access controls, install unapproved dependencies or run destructive repository operations without authorization ([security](./SECURITY.md)).

## Completion report

Report the implemented behavior, changed files and requirements, tests added or changed and why, actual verification results, coverage and parity evidence, known limitations and blocked checks, compatibility implications and decisions needing approval. Never claim qualification without evidence. Stop at the authorized milestone.

## Commands

```bash
pnpm check
pnpm test
pnpm verify
pnpm docs:check
pnpm arch:check
```

`lint` is static policy. `typecheck` is parse/load. `test` is behavior. `check` is the non-artifact static/load/tooling gate (Godot `--import` first; does not re-run behavior suites). `build` is artifacts only. `verify` is check then test then build. Command contract: [docs/reference/tooling.md](./docs/reference/tooling.md).
