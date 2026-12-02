# core/ — local rules

Root rules apply ([AGENTS.md](../AGENTS.md)). Reference: [C++ core](../docs/reference/core.md), [engineering standards](../docs/reference/engineering.md).

- Google C++ Style, C++20: `PascalCase` types and functions (accessors too), `snake_case` variables, `snake_case_` private members, `kPascalCase` constants and enumerators, clang-format Google at 80 columns. Files stay `.hpp` / `.cpp`.
- Pure deterministic kernel (CORE-001): no clock, randomness, threads, filesystem, console, environment, Godot or provider headers. No fast-math or floating-point contraction (DET-001).
- Typed results, never exceptions or RTTI (PROD-001). Validate, then commit. Every loop, queue and cascade has a named bound (BOUND-001).
- SI units with unit-bearing names; checked arithmetic for money and bounded quantities; never `unsigned` to mean non-negative for a physical quantity; deterministic iteration and event order.
- One owner per state; stable IDs, not long-lived pointers into containers. Components share code only where they share mechanical behavior; no generalized frameworks for hypothetical content.
- Established ideal models composed by configuration (MODEL-001, REDUCE-001); tests use independent reference equations, never the production function.
- Edits reconcile runtime state (ApplyEdit): unaffected entities keep their state, only new entities initialize, and an edit that cannot be reconciled is rejected atomically. Never rebuild a run from defaults (RUN-001). Target is running or paused edits with forward undo (EDIT-001); today the core still refuses running edits (`Reason::RunActive`).
- Parts are finite catalog variants (`DefaultParams`, approved parameter sets); never introduce continuous scaling, editable stiffness/mass or a universal contribution scalar. Ports carry one domain each; an information port never links to a work input (DEVICE-001, ENERGY-001).
- The same core builds for native tests, the Godot bridge, browser Wasm and (later) server Wasm: keep the evaluation boundary coarse (one bounded call per command batch over serialized buffers), budgets as deterministic operation counts checked cooperatively, and no dependency on any engine, language runtime or provider (SERVER-001). Evaluate independent coordinates and derive coupled ones; use exact quiescence for sleeping; checked 64-bit counters; never accumulate float time.
- Authoritative changes are decided from current state and committed as ordered atomic event batches; persisted history stays replayable (SAVE-GEN-001). Scenario definitions are portable data the core validates, not code paths per lesson (LESSON-001).
- Canonical digests are protected: a formatting or refactoring change must reproduce them exactly; never re-pin without independent verification.
