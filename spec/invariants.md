# Pugo invariants

Normative, implementation-independent contracts. Code that violates one of these is defective unless the invariant has been superseded here. Each heading is a stable anchor; code cites `spec/invariants.md#<id>`.

Gameplay contracts are added here as each work package is accepted; the [core reference](../docs/reference/core.md) explains how the code meets them.

## Authority and process

### DOCS-001

Truth order is **spec > code > docs > local plans**. Committed markdown (`README.md`, `AGENTS.md`, `docs/`, `spec/`, `examples/`, `game/README.md`) is the durable, LLM-facing record. Local implementation plans live in a gitignored working-memory folder; committed markdown MUST NOT link to or cite it. Durable facts are promoted from plans into `docs/`, `spec/` or `examples/` when a work package is accepted. Enforced by `scripts/docs-check.mjs`.

### GIT-001

Agents MUST NOT create commits unless the human explicitly asks in the current request. The human commits.

### TDD-001

Every behavior starts with a failing observable test whose expected result is independent of the production code, then the smallest implementation, then refactor. The failing-first run is recorded as evidence of the change; formatting and behavior-preserving refactors instead reproduce the canonical digests, test counts and coverage exactly. A plan or design document is never evidence that a test passes.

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

### PROD-001

Expected failures are typed results, never exceptions: edits, decoders and restores return a reason and leave state unchanged. No exception crosses the GDExtension boundary. Every untrusted input (saves, imports, Variants from the bridge, future network requests) is range-checked and validated before use, and decoders fail closed. Mutations validate fully, then commit. Local checksums detect corruption; they do not prove authenticity. An invariant violation stops authoritative advancement and keeps the last valid state.

### BOUND-001

Every construction and runtime quantity has a named limit, and every loop, queue, traversal and cascade is bounded. Canonical limits are part of the rules; host budgets only decide how many ticks run now, never what a tick computes. When a budget runs out the run yields and resumes: accepted commands are never discarded and unevaluated ticks are never reported as done.

### BRIDGE-001

Godot reaches the core only through the `pugo_native` GDExtension (`game/native/`), built from the same `core/src` sources. The bridge converts values and forwards calls; it holds no rules. Unknown part kinds, ports and edit kinds are refused at the bridge, never cast into the core. State crosses as one packed array per stream per frame. The Godot bridge running a fixture reproduces the core's canonical digest.

## Gameplay

### SIM-001

One deterministic simulation (the core's `Session` class) owns a running Project's authoritative state: a fixed 60 Hz tick, a fixed substep count and order, and integer-encoded canonical state. A tick advances only through `Session::Step`. Editors, widgets and other attached views are transient attachments: they submit commands and read snapshots, and never own, advance, re-grant or reinitialize the run. Construction coordinates are quantized to the construction lattice (36 mm macro cells of 12 × 3 mm fine cells, calibrated to the 12 g, 24 × 30 mm master egg); physical motion, collision and mechanical state are never quantized to construction cells. Editor overlays and previews (timing rulers, trajectory previews) compute from the same equations as the simulation, show the actual resulting values and never change state. Rendering frequency, camera, viewport size, visibility and presentation profile never change canonical outcomes; offscreen mechanisms keep progressing; when a frame is slow, presentation work is reduced and catch-up is spread across frames, but canonical ticks are never discarded. Tick counts, revisions and Eggbucks use checked 64-bit integers, and simulated time is never accumulated as floating-point increments. Godot physics, navigation and rendering never decide an outcome; presentation reads committed state and emits intents.

### REDUCE-001

Every supported mechanical construction executes at its highest valid level of deterministic physical abstraction. Constituent Parts and their spatial configuration determine the encompassing system's geometry, state, constraints, capabilities and response to external interactions. Redundant internal motion and computation may be reduced; externally relevant behavior, independent state, timing, energy, functional outcomes and future behavior are preserved. Behavior never depends on a Device's name, grouping, inspection, or the order Parts and Links were added: the canonical simulation order comes from construction geometry. Device-specific exceptions to a model's laws are defects. Directly constrained relationships add no artificial latency; inherent operating time is kept. The rule applies at every level of the hierarchy, Devices included: qualification runs bottom-up, the highest qualified and supported reduction is selected top-down, and every mechanical state has exactly one authoritative runtime owner. Housing and ownership boundaries are not solver boundaries, and a qualified housing never by itself proves that a reduction preserves its constituents. Each constituent's Contribution — its typed mechanical, energetic, constraint, functional or informational effect on its containing assembly — is derived from its qualified configuration, state, interfaces and causal participation and composed according to the actual topology (series and parallel springs differ; an ideal transmission conserves work); there is no universal contribution scalar, and quantities with different units are never summed. Within a comparable Part family, a meaningful difference in physical capability is visible in geometry or operating envelope; no universal area-to-force rule applies across families. Containment and configuration dependencies are acyclic; mechanical connections may form cycles and are resolved by qualified constraint models, never by recursive traversal order.

### MODEL-001

Mechanisms are established ideal models (rigid bodies with frictional contact, involute spur gears and gear trains, ratchets, cams, pendulums) composed by configuration, never per-Part physics or invented equations. Exact relationships stay algebraic (a mesh ratio is `z2 / z1`, not a simulated tooth contact). Each model is tested against independent reference equations, never against its own production function.

### ENERGY-001

No mechanism creates work. There are two declared external energy sources (ENERGY-DUAL-01): the master egg cycle and bounded manual mechanical work. Pugo's replenishment of the master payload is the renewable source: work enters stores through an actual harvesting mechanism — a catcher's harvester captures `η · m · g · Δh` of the accepted master payload's actual descent from its release point, once per accepted journey, directly or through a chain of mechanisms, and transfers it over typed Work links to linked stores, shared in proportion to their free capacity; what no store can hold is dissipated, so two stores never claim the same energy. Manual work is the second source: a qualified in-world actuator (a winding key, crank or pump) supplies the bounded work of its gesture, which may drive an operation directly or wind a bounded reserve that then sustains operation until it is exhausted. Manually supplied energy can fill a reserve but can never autonomously replenish itself; sustained autonomous replenishment must derive from the egg cycle. Stored energy is one physical quantity whichever source filled it, distinguished only by provenance, never duplicated through transfer. Information ports (events, values) can never link to a work input, and an abstract count, event or UI click supplies no work — only a qualified actuator does. Every machine-driven operation draws its declared work from a connected reservoir: it waits while that reservoir is short, and is refused as unpowered when none is connected. Every store starts empty when it is placed, duplicated, imported or a run begins, and a saved store can never hold more than its capacity. Winding a full reserve adds no energy. A Device's validity and housing never depend on its charge; Eggbucks never convert into work, and charging, winding or transferring work never settles Eggbucks (only completed qualified productive operation does, ECON-001).

### INPUT-001

Manual and automatic inputs drive the same simulation operation. An accepted input is never silently dropped: it is applied, held in a bounded buffer, or refused with a reason. A full buffer never fabricates an outcome. A starved machine operation never blocks a manual one.

### RUN-001

A Project has at most one active run, and one run is active at a time. It keeps progressing while Pugo is closed, until the player pauses it; pausing asks first. Application lifecycle is independent of the run: losing focus, minimizing, hiding or freezing a browser tab, sleeping, disconnecting or closing never pauses it; only a committed pause does. Reopening shows the reconciled current state, never a visual replay of elapsed history. A Project is one persistent game run with two execution states, paused and running, plus archived (kept without advancing): there is no reset, restart, rewind or stop-to-initial, and a Project ends only when the player deletes it. Creating a Project is one atomic, idempotent genesis (unique identity, persisted seed, tick zero, zero Eggbucks, exactly one starter grant); opening one continues it and never re-grants or reinitializes. The run's state initializes exactly once, when the Project is created; resuming, restoring, replacing an egg, changing the view or rebuilding presentation never reinitializes it. Construction edits are atomic transactions allowed while the run is paused or running; each previews non-authoritatively, commits at a deterministic command boundary, and reconciles the existing runtime state (unaffected state, payloads, elapsed time and earnings are kept, only new entities initialize); editor undo is forward-safe — it issues an inverse edit against current state and never rewinds simulation, elapsed time, earnings or charge. Wall-clock time only requests ticks: a run ledger converts eligible active time to a target tick (integer microseconds, time moving backward is ignored), and catch-up runs those ticks deterministically in bounded chunks. The kernel never reads a clock. Saved runs follow SAVE-GEN-001.

### LIVE-001

The running simulation is a live mechanical playground. A player, a compatible physical contact and a linked actuator are sources of actuation for the same reduced models and admission rules; player input requests actuation and never writes state directly. Viewing and editing are separate modes, independent of running and paused: Device controls operate only while viewing a running Project; editing works on a running or paused Project, disables Device controls and never pauses or resets it; operating a Device never opens the editor. Live Device controls (pressing, turning, resetting a counter's register) never ask for confirmation; only application lifecycle actions (pausing, switching the active run, deleting a Project) confirm. A local reset zeroes only its register through its mechanism: pending accepted inputs are kept and lifetime totals, run time and other Devices are untouched.

### SAVE-GEN-001

A run is saved as one generation that binds its Project, run ledger and checkpoint under a digest, written atomically with the previous generation kept. Loading validates every part through the core and falls back to the previous generation; if none is valid, the construction opens in a protected recovery state with the damaged files kept, and the run cannot resume: the player may continue the design as a new Project or delete it. A saved run is never reset or rebuilt from tick zero. Every authoritative change is decided from current state and committed as an ordered, atomic event batch, and the Project keeps an append-only history sufficient to replay the whole run deterministically: genesis, acquisitions, construction and configuration edits, accepted external commands, authorized advancement intervals (recorded as tick ranges with the model, configuration, numerical and random-state versions that produced them, never one record per tick), outcomes, settlements and lifecycle changes. Every accepted external command is recorded before it can be lost; a generation records the last command it contains and recovery replays the commands that follow it, so durably acknowledged inputs are neither lost nor executed twice. Snapshots accelerate restore and never replace history; history may be compressed or archived but is never discarded in a way that breaks replay. Editor undo appends a new edit. (Transition: the shipped input journal is compacted to what the backup generation needs; the append-only history lands in the E2E foundation milestone.)

### EDIT-001

Construction edits apply while the run is paused or running through one editor, validation and reconciliation path: a preview never changes canonical state, and a confirmed edit commits atomically at a deterministic command boundary, keeping unrelated state, payloads, elapsed time and earnings. The editor never creates energy, objects or value — a raised weight or charged reserve is reconciled or the edit is refused. An upgrade adopts the edited Project and keeps the run's progress. (Transition: the core currently refuses edits during an active run (`Reason::RunActive`); running edits land in the E2E economy milestone and until then the target above is the contract, not yet the implementation.)

### ISOLATION-001

Lesson runs (and ghost runs, when they arrive) are isolated: they never become the active run, never persist progress, and never change a library Project unless the player explicitly keeps the result as a new Project.

### RECOVERY-001

An egg can crack; that fails one journey, never the run. Resting is not failure: a master payload at rest outside every catcher is first only suspected stuck, and is recovered as trapped after a longer declared interval (an explicit recovery heuristic, not proof it could never move). Supported holding mechanisms take precedence over both. Failed journeys harvest nothing. A caught egg returns to Pugo after `T0`. A failure replaces the egg after `T0 · (1 + α · min(d / H, r_max))`, with a minimum extra delay, where `d` is the distance from the failure to the catcher and `H` the release height. Failing beside the catcher therefore always costs more than a catch, and farther failures recover more slowly.

### HOUSING-001

Parts are indestructible, maintenance-free and never wear. Components and Devices stay visible as their organized constituent mechanisms; there are no appliance shells that hide them. Housing is the derived, grid-aligned open perimeter of a qualified Component or Device: it follows the union of its constituents' occupied cells and operating envelopes and leaves openings at exposed integration interfaces. It is presentation only — no mass, collision, occupied cells, energy, state or readiness meaning — appears when the configuration is structurally qualified and persists while idle, unpowered or obstructed; Component and Device borders are visually distinct, and grouping never creates physics. A real case, plate or barrier is a declared support Part with ordinary (optionally padded) material contact. Nesting never duplicates physical geometry or state. While editing, the border's exposed integration points show their connection family; once connected, the occupied points and the shared seam disappear so connected mechanisms read as one silhouette, without merging their identity, state, qualification or economics, and disconnecting restores them.

### MOTION-001

Presentation derives from committed canonical state and never influences it. Mechanical motion preserves each operation's start, end and duration in simulation time; visual simplification (fewer oscillations, simplified fast rotation) changes only frequency content, and coupled mechanisms share one phase. Animation completion never advances mechanics. Each mechanical transform has exactly one interpolation owner (either canonical snapshot interpolation or Godot's built-in interpolation, never both); angles interpolate unwrapped; a contact, release or reversal inside a step is never erased by interpolation; and spawn, replacement, restore and teleport reset interpolation history. After restore or catch-up, presentation is rebuilt from current state; historical events are never replayed.

### NARRATIVE-001

Narrative is presentation. It is driven by committed gameplay facts, never completes an objective, never pauses, resets or changes the simulation, and never replays history after catch-up. Pugo is the only character. Instructions, diagnostics, recognition, mechanical discovery and hints are System Messages — the game's own sincere, accurate and kind voice, never a narrator character and never sarcastic toward the player — and stay available with narrative off or skipped; routine Device introductions carry no framing prose. Cutscenes and reactions are configured sequences of bounded presentation actions that can show messages, frame the camera, highlight, play clips and feedback and hold, but can never grant currency, advance time, change mechanical state or issue a completion; recognition is committed before any sequence begins. Ordinary running Projects stay quiet: reactions are eligibility-based with cooldowns, diagnostics outrank jokes, and nothing queues for the player's return. Pugo's remarks never grow sharper when a player struggles, fails, uses hints or accessibility features, or takes longer. The game always credits the player: objective, lesson and challenge recognition and earned rewards are never withheld, shared, shrunk or delayed by character dialogue, and any character punchline follows the achievement presentation, which stays visible afterwards.

### LESSON-001

A lesson or challenge is an isolated scenario on the same core with goals observed from committed events. A lesson teaches a mechanic; a challenge asks the player to solve a problem with mechanics already taught and accepts any valid solution. A goal completes only from the real behavior it names (L01: a real press reaches the counter, a real reset returns a nonzero register to zero, and a real egg lands intact in the catcher), never from a scripted shortcut, a preview, an animation or an initial state that already satisfies it. Every lesson and challenge is a validated, versioned, portable configuration of the real Workshop — catalog references, placement, initial state, inventory, economy policy, permissions, constraints, objectives built from a bounded set of typed predicates, hints and presentation references — run by one shared scenario runtime; there is no tutorial engine, per-lesson controller, challenge physics, lesson economy or arbitrary scripting. Delivering the same committed events in different batches yields identical results. Lesson Eggbucks, inventory, stored energy and elapsed time never transfer to a personal run; a completion is an account record of what was learned and never gates construction, technology or entitled content. A completion records exactly what was learned: operating a prebuilt Device is familiarization, never construction. Mechanical explanations show only structure and verified behavior that exist; a connection is never presented as a verified activation. (Transition: the shipped L01 definition is compiled into the core; configuration-loaded scenarios land with the L01 requalification.)

### ABSTRACTION-001

The player arranges visible mechanical building blocks; the engine's internal representations are not player construction primitives. Casual and advanced players use the same Parts, grid, connection rules and physics. Every Part is a finite, engineered catalog variant: players move, rotate, reflect where legitimate, select another variant, replace a compatible Part, compose and set a Device's legitimate operating controls, but never scale a Part, type a physical parameter or edit its rated contribution; an upgrade that needs more room is a variant replacement, never a stretch. Every ordinary Device and core progression path is buildable from catalog defaults, curated templates and variants, without custom definitions. Custom Assemblies, Components and Devices saved to the personal toolbox resolve to the same canonical representation as catalog definitions, at most at the level of composing functional mechanisms and Circuit Logic primitives, never bit-level gates or internal primitives; a definition may not contain itself; naming an Assembly never grants physics or earnings, and a custom Device earns only by satisfying a recognized functional outcome contract. A saved definition captures configuration and relative placement, never live counts, stored energy, earnings, identities or history. Switching a Component's configuration is a validated edit (running or paused) that keeps saved templates, never rewinds unrelated simulation state, and never creates energy, objects or value. (Transition: today's kinds already use finite parameter sets; templates and custom definitions are not yet implemented.)

### ECON-001

Eggbucks belong to one Project's game run. Every new Project starts at zero; the ledger keeps `balance = earned + refunded − spent` with nothing spent beyond what was earned and refunded, and a checkpoint that breaks the identity is rejected. Only a qualified Device outcome earns: a Part, Component or Assembly never earns on its own, a completing part belongs to at most one Device of a given function, and each committed completion earns exactly once, equally for manual and automatic sources and at the same base value whether the energy was supplied manually or by the egg cycle. Earnings are paid on a completed qualified productive operation, never on input, and never on charging, winding or transferring energy. A local reset never takes earnings back. Eggbucks never create physical work. Ghost and lesson runs never publish to a personal ledger. Eggbucks are also the Project's one construction currency: acquiring a Part, Component or Device spends current balance (not lifetime earned) and grants reusable Project ownership, and the first acquisition of a prepared capability both discovers it and buys its first instance. A confirmed purchase is one atomic, final, idempotent transaction — exact debit, ownership granted exactly once — and is never undone; placement is separate and reversible, so returning installed equipment to inventory never refunds the purchase and reusing owned equipment costs nothing. Infrastructure Parts are flat-priced; repeated productive modules may use a qualified escalation; a prepared assembly of separately purchasable Parts is never double-charged against those Parts. A Project can always recover a productive starter configuration from its protected starter grant without a new grant. Mechanical contribution is not economic contribution: power, transmission, automation, storage, footprint, Part count and energy expenditure never earn or multiply by themselves; an outcome settles once at its owning Device from its deduplicated set of productive contributions, and diminishing returns apply only to Eggbucks. Owning a DLC makes its definitions available to build immediately but never places equipment in a Project; equipment is still acquired with that Project's Eggbucks.

### STAT-001

Statistics are derived from committed outcomes and never change mechanics, rewards or progression; Stats panels, inspection depth and housing never alter results. Each metric declares its type, unit and upward aggregation; ratios are derived from their numerator and denominator, never stored. Shared work, reserves and outcomes are counted once at every scope. Per-Device outcome and Eggbucks statistics reconcile exactly with the project ledger, and a checkpoint whose Devices claim more Eggbucks than the ledger earned is rejected. A statistic a reduced model cannot reconstruct is shown as unavailable, never estimated. Player-level statistics are lifetime history folded once per committed event from personal runs only, and no Player-level spendable Eggbucks exist. An outcome's cause follows its causal chain: a journey's catch is manual when the player released that egg and automatic when a cycle did.

### ACH-001

Achievements, the Inventor's Catalog and Workshop Completion are evaluated by one condition evaluator over committed evidence (Player statistics and lesson receipts) and recorded as permanent receipts, each exactly once. They survive new Projects and Project deletion, grant only recognition, discoveries, cosmetics and titles, and never grant Eggbucks, energy or production. Ghosts, previews, tests and lesson mechanics never earn them; free-core completion never requires paid content or CustomComponents.

### AVATAR-001

Pugo's presentation is read-only. One presentation director chooses his reactions from committed facts by meaning (direct input, release synchronization, lesson beats, first successes, incidents, ambient), plays first successes once per run, rate-limits incidents and plays nothing during catch-up or replay. Comedic timing never delays mechanics, input, objectives or rewards. Cosmetics, motion settings, Quiet mode and hiding Pugo never change the simulation: release timing and position come from the canonical platform, not the art.

### ANALYTICS-001

Product analytics and diagnostics never decide gameplay and the game works without them. Optional product analytics are off until the player consents, accept only allowlisted events with typed properties that cannot carry player text, and are cleared when consent is revoked. Private content (project names, custom designs, checkpoints, messages, typed input, credentials, unrelated computer activity) never enters ordinary telemetry. Expected mechanical failures are statistics, not diagnostics.

### LOGIC-001

Category: gameplay. Mechanical automation, Circuit Logic (player-facing "Logic") and any valid hybrid are equally legitimate; no lesson, challenge, achievement or progression path requires one form when another achieves the same observable outcome, and none earns more for its form. Logic has exactly six atomic primitives — Set, Calculate, Compare, Choose, Remember, Wait — which are the only declared black boxes; composite Logic is inspectable down to them, and all six are free. Information is typed (Event, Condition, Number, Selection, plus the Action request interface into a Device); zero, false, no event, unavailable, stale and invalid are distinct; one source per input, never automatic summing. Physical, power and information domains are separate: a signal never carries energy or moves anything, and Logic only requests Actions that Devices perform with their own energy; internal computation earns nothing. Logic is synchronous and step-indexed, `(L_{n+1}, O_{n+1}) = F(L_n, I_n, C)`: step `n` runs at the commit boundary closing tick `n` from that tick's Events and the state `S_{n+1}`, and its requests apply in tick `n+1`, so feedback always crosses at least one tick and zero-time loops cannot exist. Execution is bounded (bounded integers, invalid on overflow, a primitive budget and a per-step bound); universality is claimed only under idealized unbounded assumptions. Logic consumes egg-derived power on demand (`E_logic = Σ N_i · e_i + P_idle · Δt`, idle power only while work is pending, no retention cost, one shared allowance per assembly) and is never a source. Logic state is canonical state, identical across builds and environments. Dedicated marble computers and Turing Tumble-style computing are retired; retired identities are never reused. (Transition: not yet implemented; the first slice follows L01.)

### DEVICE-001

Construction is recursive composition: a Part has one atomic mechanical responsibility; an Assembly is any arrangement and carries no functional qualification; a Component is an Assembly qualified for one reusable mechanical responsibility (a Subcomponent is a nested Component); a Device is an Assembly qualified for one primary productive purpose. A Device is a configured assembly whose members satisfy its functional contract (Counter: a counter; Journey: a dropper and a catcher); an unqualified function is rejected. A Part belongs to at most one Device. Containment is not integration: an external automation or power source that drives a Device (the starter turnstile included) stays separately owned and outside its housing, and integration points stay open. Parts, Components and Devices connect through the same typed port contracts: a connection is accepted only when geometry, physical domain, kinematics, load capacity and topology are all compatible, never because shapes touch or areas match; mechanical work, information and human interaction are distinct domains, an information port never carries work, and an exported assembly port references exactly one real endpoint without copying its state or energy. Players see each exposed port's family — Turn (rotary), Push / Pull (linear) or Pass (payload), with structural Attach handled automatically — derived from its port contract; a shared family suggests but never guarantees compatibility, and the editor never snaps an incompatible pair. Information ports form a separate Signal family drawn as thin dashed directed wires with a type glyph and label, never a mechanical family color (LOGIC-001). A structurally qualified Device keeps its identity and housing while idle, unpowered or obstructed; structural qualification, operational readiness and productive completion are separate facts.

## Web

### WEB-001

The game uses the Godot Compatibility renderer on every target (desktop and mobile browsers included). Forward+ and Mobile renderers are not used.

### WEB-003

The Web export is single-threaded (`variant/thread_support=false`): no `SharedArrayBuffer`, so no cross-origin isolation headers are required and the game runs inside a non-isolated itch.io iframe.

### WEB-004

Build once, serve everywhere: one Godot source produces one canonical Web artifact at `dist/game/web/` (`pnpm game:export:web`). `pnpm game:stage:web` copies it unchanged into `apps/web/public/game/` so `/play` serves it from our own origin; the same bytes are the itch.io upload. Staging fails closed on a missing or incomplete export.

### SERVER-001

Category: architecture. Account Projects are server-authoritative: clients predict locally with the same core, and the hosted Game API evaluates submitted command batches with the same portable C++ core compiled to server WebAssembly, then commits one atomic event batch to the database. TypeScript orchestrates and never reimplements mechanics, economy, contribution or configuration validity; the database commits; Godot presents. There is no per-tick server process or scheduled advancement: elapsed progression is authorized by server time and reconciled on demand, long catch-up resumes from durable cursors toward a fixed target, and an execution deadline only decides where evaluation yields, never its result. One gameplay session per Project holds authority, fenced at every commit. Anonymous players need no account: a temporary guest principal owns server-authoritative Projects under guest entitlement and retention policies with the same Project implementation and physics as accounts; converting to an account moves those Projects by atomic ownership transfer and settles eligible progression exactly once, while locally played Projects import as designs only, without their unverified progression. Command identity is bound to its payload, so retries produce exactly-once effects; client timestamps, outcomes, currency and digests are never authority; caches and instance memory are never authoritative; an uncommitted economic operation is never acknowledged; and service unavailability never resets or replaces a Project. Until the local end-to-end gate is accepted, every hosted service is a typed port whose local adapter runs the same pipeline and passes the same conformance suite the hosted adapter must later pass. (Transition: no hosted service exists yet; the local authority adapter and conformance suites land in the E2E foundation milestone.)

### ENV-001

Category: architecture. Owner: [web concept](../docs/concepts/web.md#environments). Pugo is one application in every environment; environments differ only in configuration and service adapters. Three axes stay separate: `NODE_ENV` keeps its framework meaning (development, test, production), `APP_ENV` names the deployment environment (development, preview, staging, production) and `SERVICE_MODE` names the service implementations (stub, integrated). Local development defaults to `development` + `stub` and needs no account, credential or network after install; preview, staging and production refuse stub services. One validated configuration boundary reads environment variables, and implementations are selected once at the composition root. Only explicitly public values reach clients, and client configuration is never a security boundary; secrets never appear in logs or reports. Offline game services (local Projects, guest play, unverified runs) are a player feature distinct from development stubs, and a locally completed operation never gains server-verified status. Server code never relies on durable process memory, server-local files, exactly-once or ordered delivery, or client time. The deterministic kernel is environment-free: `S_{n+1} = F(S_n, I_n, R)` with a versioned ruleset `R`; gameplay rules never come from deployment variables, and the same core artifact produces identical digests in every environment.

### WEB-005

Play admission resolves a surface, in order: the staged export on this origin, the published itch.io page, the local Godot serve, else "not published". Components never branch on hostname or on itch; they receive a resolved destination from `apps/web/src/config/runtimeConfig.ts`.

### WEB-006

Community destinations are purpose-named (Discord = community, Patreon = support). An unconfigured destination renders an inert, announced "Coming later" stub; a URL is never invented. Configured destinations are https only and say that they open a new tab.

## Art and presentation

### ART-001

The only authored raster illustrations are the Pugo, egg and marble sprites registered in `game/src/presentation/sprites/pugo_sprites.gd` and recorded in `game/assets/sprites/sprites.json`. Every other gameplay visual is procedural Godot geometry (Polygon2D / CanvasItem). Presentation reads committed state and never decides gameplay outcomes; sprite bounds never define collision or physical size. Enforced by `game/scripts/lint.mjs`.

### UX-001

One palette is shared by the game (`PugoPalette`) and the site (`apps/web/src/app/globals.css`): eggshell canvas, golden-orange mechanism, teal protection, charcoal ink. In the game world teal marks padded contact surfaces only. Connection indicators use muted red (Turn), blue (Push / Pull) and green (Pass), each paired with a motion symbol, distinct from teal, shown only while editing. Text pairs reach 4.5:1 and essential boundaries 3:1; color never carries meaning alone; primary touch targets are at least 44×44 CSS px; titles are sentence case. Enforced by `apps/web/src/app/theme.test.ts` and `game/tests/presentation/test_palette.gd`.

### KNOLL-001

Category: domain. Owner: [UX and visual language](../docs/concepts/ux.md). Living Knolling organizes the application, never the player's creations. Presentation and organization (catalog grouping, grid visibility, inspection views, transitions, group names, camera) never restrict a configuration that the mechanical, progression and resource rules permit, never affect configuration validity, operational success or challenge success, and never change the canonical trajectory. Organization tools are optional and run only when the player asks; nothing rearranges a Project unsolicited. Workshop neighborhoods and named groups are organizational metadata only: no zones, adjacency bonuses, penalties or execution boundaries. Tidy respects geometry, required connections, capacity, pins, ownership, operating envelopes and live state before any aesthetic preference, and discloses a change in timing, energy or behavior instead of claiming equivalence. Basic editor conveniences (selection, alignment, camera) are never gated behind progression. Verified by the creative-freedom and presentation-independence regression tests as those features land.

## Quality

### COVERAGE-001

Every authored production source file reports 100% line, function, branch and statement coverage per file, with no ignore, exclude, expect or disable pragmas and no lowered thresholds. TypeScript is measured by Vitest (`perFile: true`). C++ is measured by clang source-based coverage (`llvm-cov`): every `core/src` file at 100% lines, functions, regions and branches as integer counts. GDScript is measured by execution coverage from a qualified collector over an inventory of every first-party script, presentation and UX/UI included. Each script is classified as measured, no executable code (verified independently of the collector), unmeasured or invalid measurement; unmeasured executable code and invalid measurements block qualification. A collector qualifies only when calibration fixtures with known truth (both outcomes of a conditional, a conditional without else, nested conditions, match arms, loops with zero and several iterations, short-circuit expressions, repeated calls, an uncalled function) report exactly as expected under warnings-as-errors, on the pinned engine or with its differences understood. For GDScript, 100% means lines and functions at 100%, branches at 100% where calibration proves the measurement reliable (a metric calibration cannot prove is reported unverified, never passed and never silently dropped), every critical state transition executed by a test, and zero suppressions. Until a qualified collector reports that, GDScript coverage qualification is blocked, and its measurements are reported separately from behavioral results. The structural manifest (every `class_name` referenced by a test, every suite registered) is supplemental evidence, never a substitute. An unmeasurable layer is a blocker, not an exemption.

### TEST-TRUTH-001

Every behavioral test asserts its fixture, the perturbation, the production call and the contract. A case with zero assertions fails its suite. Release code never uses `assert()`. Engine errors outrank a self-reported PASS: a harness run that prints `PASS` after a `SCRIPT ERROR` is a failure.

### ZERO-TOLERANCE-001

Zero warnings and zero errors, with no suppression of any kind: Godot warnings are errors (`project.godot` sets every GDScript warning to error); compiler and clang-tidy warnings are errors; and `@warning_ignore`, `NOLINT`, `@ts-ignore`, `@ts-expect-error`, `eslint-disable`, coverage-ignore comments, warning-disabling pragmas and first-party `-Wno-` flags are never used. The finding is fixed instead. Enforced by the lint scripts and the suppression scan in `scripts/check-integrity.mjs`.

### ENG-STYLE-001

Category: engineering. Owner: [engineering standards](../docs/reference/engineering.md). First-party canonical C++ follows the Google C++ Style Guide (C++20, Google naming and formatting); GDScript, scenes and Resources follow the official Godot conventions for the pinned version; the GDExtension bridge follows godot-cpp conventions, because its registered methods are Godot API; TypeScript follows the Google TypeScript Style Guide where compatible with Next.js. Registered methods, serialized keys, stable identifiers and requirement IDs are never renamed for style. Verified by clang-format, clang-tidy naming, the Godot parser and lints, and ESLint.

### ENG-TOOLCHAIN-001

Category: engineering. Owner: [ADR 0001](../docs/architecture/decisions/0001-toolchain.md). Every tool that decides a result is pinned (Godot and export templates, godot-cpp, LLVM, Emscripten, Node, pnpm and the formatters and analyzers), and `pnpm doctor` reports the actual versions and fails on a mismatch without downloading anything. Toolchain changes are deliberate and separately qualified.

### ENG-HARNESS-001

Category: qualification. Owner: [tooling](../docs/reference/tooling.md). A mandatory check can never pass silently: a missing tool, a failed subprocess, zero discovered tests, an unmeasured first-party file, a timeout, stale evidence or a skipped required step is a failure with a nonzero exit, and every report names its step, requirement, reproduction command and evidence. The harness is tested against deliberately broken fixtures (`test:tooling`).

### ENG-CI-001

Category: qualification. Owner: [tooling](../docs/reference/tooling.md#continuous-integration). CI evidence is trustworthy only when it is pinned, least-privileged, complete and fresh:

- Every third-party dependency that decides a result is pinned to an immutable identity (a commit, a digest or a hash-locked version), and updates arrive as reviewed changes.
- Untrusted contributions cannot obtain write access, secrets or a privileged trigger, and untrusted text never reaches an executable script. Trusted deployment workflows may hold scoped permissions without weakening this.
- One always-running required gate fails unless every lane succeeded, and a lane's evidence counts only if it covers the trusted list of required checks, so a skipped, cancelled or partial run cannot pass.
- `verify`, CI and release qualification bypass task caches; development commands may cache and say so.
- The effective compiler and SDK are checked against the pin's stated policy (family or exact build) and recorded.

How each rule is enforced is documented in [tooling](../docs/reference/tooling.md#continuous-integration) and proven by the harness tests.

### ENG-POLICY-001

Category: engineering. Owner: [engineering standards](../docs/reference/engineering.md). Protected policy files (coverage gates, analyzer profiles, compiler numerical flags, this file, digest pins, CI workflows, agent hooks and permissions, export presets) change only with a separate explanation and explicit approval, and a failing test never justifies weakening its own gate. Agent hooks ask before editing them.
