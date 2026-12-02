# Engineering standards

See also: [C++ core](./core.md), [Godot conventions](./godot.md), [tooling](./tooling.md), [testing](./testing.md), [invariants](../../spec/invariants.md#eng-style-001)

Pugo adopts established upstream standards and records only its adoption policy, its chosen profiles and its stricter requirements here. Style rules govern how a requirement is implemented; they never change what the requirement means. Where a general recommendation conflicts with a Godot API convention or an approved physical requirement, the narrower contract wins and the reason is written down here.

## Which standard governs what

| Domain                                  | Standard                                                                                                                                                                                                                                                                                                                                                                                                                             |
| --------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Canonical C++20 simulation (`core/`)    | [Google C++ Style Guide](https://google.github.io/styleguide/cppguide.html)                                                                                                                                                                                                                                                                                                                                                          |
| GDScript, scenes, Resources             | [Godot GDScript style guide](https://docs.godotengine.org/en/4.7/tutorials/scripting/gdscript/gdscript_styleguide.html), [best practices](https://docs.godotengine.org/en/4.7/tutorials/best_practices/index.html), [scene organization](https://docs.godotengine.org/en/4.7/tutorials/best_practices/scene_organization.html), [static typing](https://docs.godotengine.org/en/4.7/tutorials/scripting/gdscript/static_typing.html) |
| GDExtension bridge (`game/native/src/`) | godot-cpp conventions; registered methods are Godot API                                                                                                                                                                                                                                                                                                                                                                              |
| TypeScript gateway (`apps/web/`)        | [Google TypeScript Style Guide](https://google.github.io/styleguide/tsguide.html), with Next.js conventions where they differ                                                                                                                                                                                                                                                                                                        |
| Markdown                                | [Google Markdown style](https://google.github.io/styleguide/docguide/style.html), [documentation best practices](https://google.github.io/styleguide/docguide/best_practices.html)                                                                                                                                                                                                                                                   |
| Code review                             | [Google engineering practices](https://google.github.io/eng-practices/)                                                                                                                                                                                                                                                                                                                                                              |
| Presentation smoothness, performance    | [Godot physics interpolation](https://docs.godotengine.org/en/4.7/tutorials/physics/interpolation/using_physics_interpolation.html), [Godot performance](https://docs.godotengine.org/en/4.7/tutorials/performance/index.html)                                                                                                                                                                                                       |
| Coverage                                | [LLVM source-based coverage](https://clang.llvm.org/docs/SourceBasedCodeCoverage.html) and [COVERAGE-001](../../spec/invariants.md#coverage-001)                                                                                                                                                                                                                                                                                     |
| Physics, determinism, security, testing | [spec/invariants.md](../../spec/invariants.md), which is stricter than any style guide                                                                                                                                                                                                                                                                                                                                               |

This list is deliberately short. Use the documentation that matches the pinned versions ([ADR 0001](../architecture/decisions/0001-toolchain.md)).

## Where the styles meet

The core is Google C++; the bridge speaks Godot. A canonical `AdvanceSimulation()` is exposed by the adapter as the registered `advance_simulation()`, and GDScript calls `advance_simulation()`. Naming differences between the two are not exceptions: each side follows the standard of the interface it implements.

|                        | Core                                        | Bridge                      | GDScript                            |
| ---------------------- | ------------------------------------------- | --------------------------- | ----------------------------------- |
| Types                  | `PascalCase`                                | godot-cpp style             | `PascalCase` classes                |
| Functions and methods  | `PascalCase` (accessors included)           | `snake_case`, as registered | `snake_case`                        |
| Variables, parameters  | `snake_case`; private members `snake_case_` | godot-cpp style             | `snake_case`, private `_snake_case` |
| Constants, enumerators | `kPascalCase`                               | godot-cpp style             | `CONSTANT_CASE`                     |
| Files                  | `snake_case.hpp` / `.cpp`                   | same                        | `snake_case.gd` / `.tscn`           |
| Formatting             | clang-format, Google, 80 columns            | same                        | Godot style, tabs                   |

`.hpp` and `.cpp` are a documented repository convention; files are not renamed to `.h` and `.cc`. Registered method names, serialized keys, enum integers in saves, catalog, achievement and analytics IDs, requirement IDs, resource paths and `.uid` files are protected: they are never renamed for style.

The bridge validates, converts and forwards. It never implements physics, energy, economy or progression, and godot-cpp sources are never reformatted or renamed.

## C++ policy

- C++20 only; no C++23 features (no `std::expected`). Keep the existing typed results instead of adding a second `Result` or `Status` type.
- Value semantics, RAII, `std::unique_ptr` for exclusive ownership, references for required objects, `std::span` for non-owning views, stable IDs instead of long-lived pointers into reallocating containers. One authoritative owner per physical and economic state.
- `enum class` for discrete states, `constexpr`, `std::optional`, bounded `std::variant`, selective `[[nodiscard]]`, const correctness, `auto` only when the type is obvious. Concepts only where they clarify a generic interface; no coroutine architecture, template metaprogramming or custom allocators without evidence.
- No exceptions or RTTI in the core, and nothing crosses the bridge as an exception ([PROD-001](../../spec/invariants.md#prod-001)). Debug assertions never guard release behavior or untrusted input.
- SI units with unit-bearing names or typed quantities; checked arithmetic for money and bounded quantities; explicit rounding; deterministic iteration; no fast-math and no floating-point contraction ([DET-001](../../spec/invariants.md#det-001)). Never use an unsigned type to mean "cannot be negative" for a physical quantity.

## Godot policy

- Typed GDScript at function boundaries, signals and important state; dynamic values only at serialization and engine boundaries, validated before typed logic.
- Conventional engine facilities: scenes, Resources, Control containers, signals, `AnimationPlayer` for authored reactions, `Tween` for short transitions, canonical projection for mechanical motion. One owner per animated property. No custom UI layout, animation, dependency-injection or scene-management frameworks, no universal event bus, Autoloads only for application-wide services, no Node per hidden Part.
- Every GDScript warning is an error in `project.godot` ([ZERO-TOLERANCE-001](../../spec/invariants.md#zero-tolerance-001)).

## Enforcement layers

1. **Editor and formatters:** `.editorconfig`, clang-format, Prettier, and gdformat where qualified.
2. **Static analysis:** compiler warnings as errors, clang-tidy, Godot warnings as errors, ESLint, markdownlint, and gdlint where qualified.
3. **Pugo architecture and domain checks:** the core and game policy lints, docs, architecture, integrity (including the suppression scan) and security checks.
4. **Behavioral qualification:** tests, coverage, native/Wasm parity, integration, E2E and performance.

Passing one layer proves nothing about another. No layer is satisfied by a suppression: `NOLINT`, `@warning_ignore`, `@ts-ignore`, `@ts-expect-error`, `eslint-disable`, coverage-ignore comments, warning-disabling pragmas and first-party `-Wno-` flags are all forbidden. A check family that is not selected in a profile is a documented profile choice below, never a waiver for a failing finding. Third-party code is isolated by ownership (system includes, ignore lists), never by reclassifying first-party code.

The ban is on an _operative_ suppression — a directive the compiler, analyzer or coverage tool acts on. A marker that appears as data (the scanner's own marker table, a negative test fixture that proves the scanner rejects the marker, or prose documenting the rule) is not operative. Two files carry the marker strings for exactly this reason and are classified by name in `scripts/suppression-tokens.mjs` (`POLICY_DEFINITION_FILES`): the policy module itself and its harness test. That list is a reviewed, by-name classification, never a directory exception, and it is the only place a marker may appear outside documentation. Do not work around the scanner — never fragment a marker string, choose `Write` over `StrReplace`, or move code to a skipped path to keep a marker out of sight. If a marker must exist as data, it belongs in a classified policy-definition file as literal text; anywhere else, resolve the finding instead.

## Agent hooks

The Cursor and Claude Code hooks (`scripts/agent-hooks/`) are a convenience and a safeguard; the harness and CI stay the authority. What is actually enforced differs by decision and client:

- **`deny` is enforced.** The shell guard (`beforeShellExecution`) and edit guard (`preToolUse`) are fail-closed, so a denied command or a denied edit (a git commit, a destructive command, an added suppression marker) is blocked, and a guard that crashes blocks too.
- **`ask` is advisory in Cursor.** For a protected policy file ([ENG-POLICY-001](../../spec/invariants.md#eng-policy-001)) the edit guard returns `ask`, but Cursor's `preToolUse` does not surface it as an interactive approval — the edit proceeds. Claude Code honors `ask` as a `PreToolUse` decision. So protected-file approval is an agent instruction and an owner-review expectation, not an enforced boundary on Cursor. Do not claim it enforces protection; treat a protected change as owner-gated by convention, and keep genuinely load-bearing prohibitions as `deny` rules, which are enforced.
- **Owner recovery.** Because the guards import shared code and fail closed, a broken shared module (`io.mjs`, `policy.mjs`) blocks every edit and command, including the repair. Recover by fixing the module directly on disk, or by disabling the two guard hooks in Cursor Settings → Hooks for one step. Change shared hook code in a single atomic write; the harness spawns every entry script as a subprocess so a load-time failure is caught by `test:tooling`, not by a user at runtime.

## Verification modes

| Mode                    | Command                                                  | When                         |
| ----------------------- | -------------------------------------------------------- | ---------------------------- |
| Fast feedback           | `pnpm check:changed`                                     | while iterating              |
| Change qualification    | `pnpm check`, then `pnpm test`                           | before reporting a task done |
| Milestone qualification | `pnpm verify`, exports, E2E, performance, human evidence | before promoting a milestone |

The harness decides what is mandatory. A missing tool, zero discovered tests, a timeout or a skipped mandatory step is a failure ([ENG-HARNESS-001](../../spec/invariants.md#eng-harness-001)).

## Analyzer profiles

- **clang-tidy, core** (`core/.clang-tidy`): broad families with warnings as errors (bugprone, cert, clang-analyzer, cppcoreguidelines, misc, modernize, performance, portability, readability). Not selected, with reasons: `modernize-use-trailing-return-type` (style preference contrary to the codebase), `readability-magic-numbers` and `cppcoreguidelines-avoid-magic-numbers` (published algorithm constants and test vectors read best as literals; named constants are used where a value carries meaning), the two unchecked-container-access bounds checks (indexing is loop-bounded over fixed-size arrays, and `.at()` would add throwing paths inside `noexcept` kernels), and `readability-trailing-comma` (not a Google rule and in conflict with the authoritative clang-format layout; clang-format owns layout). The profile also selects the `google-*` family and enforces the naming table above through `readability-identifier-naming`. Ordinary local `const` variables keep variable case, as Google allows; only `constexpr` and program-lifetime constants take the `k` prefix. The core was migrated to this profile with clang-tidy's own exported fixes (`pnpm tidy:inventory` / `pnpm tidy:apply`, one naming category per batch, narrowed to the naming check). Where a function would have shared its type's name (`runtime()` returning `Runtime`), it was first given a verb that says what it does (`FindRuntime`, `GetSnapshot`, `ClassifyFracture`).
- **clang-tidy, bridge** (`game/native/src/.clang-tidy`): the same families plus `google-*`, with a godot-cpp naming profile (CamelCase classes, `snake_case` functions/methods, Godot's leading underscore on registered hooks). Also not selected, with reasons: `modernize-use-auto` and `cppcoreguidelines-special-member-functions` (both originate in the mandatory `GDCLASS` macro expansion), the pointee half of `misc-const-correctness`, and `readability-trailing-comma` (same formatter conflict as the core).
- **ESLint, web** (`apps/web/eslint.config.mjs`): `@eslint/js` recommended, typescript-eslint `recommendedTypeChecked` (type-aware, so floating promises and unsafe `any` flows are caught), Next.js recommended and Core Web Vitals, and React Hooks, with zero warnings allowed. Google's semantic rules are added on top: `===`, braces on every control statement, one variable per declaration, interfaces for object types, `as` assertions only (never on object literals), no `public` modifier, only `Error` objects thrown, exhaustive `switch`, no focused tests (`.only`), the naming convention, and named exports. Prettier owns layout, so no formatting rule is selected. Where a framework sets the contract, the framework wins. React components are `PascalCase` functions. Next.js route-convention files (`page`, `layout`, `error`, `global-error`, `not-found`) and tool configs default-export, and `NEXT_PUBLIC_*` keys keep the environment's `UPPER_CASE`. Google's mandatory `default:` case is not selected: the type-checked exhaustiveness rule gives the same guarantee without the unreachable branch that COVERAGE-001 forbids.
- **Compiler warnings:** the core and the bridge both build with `/W4 /WX -Wpedantic -Wconversion -Wsign-conversion -Wshadow` (clang-cl) or the equivalent `-Wall -Wextra -Werror` set; godot-cpp is included as a system header.

## Changes and review

- Formatting, behavior-preserving refactoring and intentional behavior changes are separate batches. Each ends at a full gate run that reproduces the canonical digests, parity, test counts and coverage.
- Every behavior change starts with a failing test ([TDD-001](../../spec/invariants.md#tdd-001)).
- Review covers design, functionality, correctness, complexity, ownership, performance, robustness, tests, compatibility, naming, comments, documentation, security and UX. Severities: Blocker, Major, Minor, Nit, Question.
- Protected policy files (coverage gates, analyzer profiles, compiler numerical flags, `spec/invariants.md`, digest pins, CI workflows, agent hooks and permissions, export presets) change only with a separate explanation and explicit approval ([ENG-POLICY-001](../../spec/invariants.md#eng-policy-001)).
- Status words: Proposed, Approved, Implemented, Verified, Qualified, Blocked, Deferred, Superseded. Nothing unmeasured or unexecuted is reported as passed.
