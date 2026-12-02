# Contributing

Pugo is developed by humans with AI assistance. Humans own the software and make every commit; agents propose changes and the harness and CI enforce the rules ([AGENTS.md](./AGENTS.md), [engineering standards](./docs/reference/engineering.md)).

## Workflow

1. Read the owning docs and the invariants the change touches ([spec/invariants.md](./spec/invariants.md)).
2. Write a failing test with an independently derived expected value, then the smallest change that passes, then refactor ([TDD-001](./spec/invariants.md#tdd-001)).
3. Iterate with `pnpm check:changed`; before asking for review run `pnpm check` and `pnpm test`; before a milestone run `pnpm verify` ([tooling](./docs/reference/tooling.md)).
4. Update the owning docs and invariants in the same change.
5. Commit when the gates are green. Hooks never replace review, and CI is the authority.

## Change classes

Keep these in separate commits:

| Class                 | Example                             | Expected result                                      |
| --------------------- | ----------------------------------- | ---------------------------------------------------- |
| Mechanical formatting | indentation, line wrapping          | no behavior change; identical digests and coverage   |
| Refactoring           | extract a helper, clarify ownership | qualified behavior preserved                         |
| Feature or correction | fix energy transfer                 | deliberate behavior change with a failing-first test |

## Review

Reviewers judge design, functionality, correctness (physical and domain invariants), complexity, ownership, performance, robustness, tests (would they catch a real defect), compatibility (saves, schemas, registered Godot APIs), naming, comments, documentation, security and UX. A change that passes every test but adds needless complexity or duplicates an existing system can be rejected.

| Severity | Meaning                                                                      |
| -------- | ---------------------------------------------------------------------------- |
| Blocker  | incorrect behavior, security flaw, invariant violation or release regression |
| Major    | significant architecture, test, recovery or maintainability problem          |
| Minor    | localized deficiency worth fixing                                            |
| Nit      | optional polish                                                              |
| Question | ambiguity that needs an answer                                               |

Each significant finding names the location, the requirement, the defect, its consequence, the correction and how to verify it.

## Protected files

Coverage gates and thresholds, analyzer profiles (`.clang-tidy`, `.clang-format`, gdlint and markdownlint configs), compiler numerical flags, `spec/invariants.md`, digest pins and golden data, CI workflows, agent hooks and permissions, and export presets need a separate explanation and explicit approval, especially when a change relaxes validation ([ENG-POLICY-001](./spec/invariants.md#eng-policy-001)). A failing test never justifies weakening its own gate.
