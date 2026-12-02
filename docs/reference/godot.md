# Godot conventions

See also: [core](./core.md), [testing](./testing.md), [tooling](./tooling.md), [assets](./assets.md), [invariants](../../spec/invariants.md)

## Runtime

Godot **4.7.2-stable** is authoritative (`scripts/godot-bin.mjs` refuses any other version). Point `GODOT_BIN` at the 4.7.2 console binary or put `godot` on PATH. Compatibility renderer everywhere (WEB-001); single-threaded Web export (WEB-003).

## Project layout

```text
game/
├── project.godot          main scene, warnings-as-errors, Compatibility, eggshell clear color
├── export_presets.cfg     canonical Web preset (committed; never invented by scripts)
├── pugo_native.gdextension  loads game/bin/pugo_native.<platform>.<target>.<arch>.nothreads.(dll|wasm)
├── native/                the GDExtension bridge (C++; `.gdignore`, never imported)
├── assets/sprites/        the three ART-001 sprites + provenance
├── assets/audio/          feedback cues + provenance
├── src/
│   ├── main/              entry scene (PugoApp root)
│   ├── app/               PugoApp, HomeScreen, PlayScreen, LessonsScreen
│   ├── domain/            ActiveRun, ProjectLibrary, LessonRunner, FeedbackRouter, LocalServices, PugoIds
│   └── presentation/      read-only projection: theme, palette, sprites, board, Pugo, cue player
├── tests/
│   ├── harness/           headless runner, TestCase, fail fixtures
│   ├── app/ domain/ presentation/   suites
│   └── suite_manifest.json
├── tools/                 headless Godot tools (script load check)
└── scripts/               Node wrappers: godot.mjs, native.mjs, lint, export, serve, templates
```

The deterministic simulation lives in the portable core, never in GDScript. Presentation never authorizes gameplay outcomes and never feeds simulation input except through admitted commands.

## Native bridge

`game/native/` is a thin GDExtension over `core/src` (BRIDGE-001), built against godot-cpp `godot-4.5-stable` (pinned commit, fetched by `game/scripts/native.mjs` into the gitignored `game/native/godot-cpp/`). On Windows it builds with clang-cl, the frontend godot-cpp supports; for the Web it builds as an Emscripten side module and the export uses the `web_dlink_nothreads` templates with `variant/extensions_support=true`. `pnpm typecheck` and `pnpm test` in `@pugo/game` build it first.

| Class         | Wraps                                                                                                                                                |
| ------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------- |
| `PugoProject` | `ProjectDocument` + `Editor`: templates, canonical bytes, `apply_edit` / `check_edit`, undo/redo, `describe`                                         |
| `PugoSession` | `Session`: `start`, `submit`, `step` (≤ 600 ticks a call), packed `bodies` / `parts` / `spills`, events, `stats`, `checkpoint` / `restore` / `adopt` |
| `PugoLesson`  | `Lesson`: observe events, goals, completion                                                                                                          |
| `PugoLedger`  | `RunLedger`: start, pause, resume, target tick, canonical bytes                                                                                      |

Edits and part data are Dictionaries checked against the known kinds and ports before they reach the core. Per-frame state crosses as one packed array per stream, with strides and field indices named in `PugoIds`.

## App shell

`PugoApp` (the `main.tscn` root) composes one `ProjectLibrary` and three screens and shows one at a time. Every screen fills the window with `set_anchors_and_offsets_preset(PRESET_FULL_RECT)`. `set_anchors_preset` alone keeps the current zero-size rectangle, and `APP test_every_screen_fills_the_window` guards against that. `PlayScreen` owns the `ActiveRun`, steps it each frame from the injected wall clock, and asks for confirmation before pausing and before deleting a Project; a Project is never reset (RUN-001). For now it offers construction only while paused; EDIT-001's running edits arrive with the economy milestone. It runs lessons as isolated worlds that can be kept as a new Project (ISOLATION-001). The inspector rebinds only when the selection, construction or run state changes. Simulation events update its existing labels in place, so a control is never rebuilt under the player's finger. Lesson checkmarks update the same way.

`BoardView` draws each housed Part (HOUSING-001) with an open-faced perimeter and openings at its integration points; the derived Component and Device borders traced around visible constituents come with the Part-level composition work. The perimeter geometry is built once per construction change and settles in briefly only when an edit adds a Component. Mechanical motion comes from canonical timing (MOTION-001): the counter's wheel sits at its committed index while its pawl rearms over the real `rearm` ticks, and a press shows a short stroke from `since_active`. Page margins follow the physical window (`PugoPage`): 12 units when its short side is under 600 px, otherwise 32.

Closing Pugo never pauses the run. `PugoApp` saves every 5 seconds and on each lifecycle notification that may precede a close; on the next launch the run catches up from its ledger.

## Persistence

`ProjectLibrary` stores everything under `user://library/`: `library.cfg` (index, names, generation numbers and the one active Project), and per Project `project.bin` (canonical document) and `world.gen`, the run's save generation (SAVE-GEN-001). A generation binds the Project bytes, run ledger and checkpoint under a SHA-256. Each write goes to a temporary file, keeps the previous version as `.bak`, then replaces the original. `load_world` validates a generation through the core, falls back to the previous one (keeping the damaged copy as `.damaged`), and otherwise reports `DAMAGED`: the construction opens, the run stays protected and never restarts, and the player may continue the design as a new Project ("Continue as new world", `PlayScreen.continue_as_new_world`) or delete it. There is no reset control (RUN-001). Every accepted manual input is journaled before it is acknowledged (`ActiveRun.submit`), and opening a world replays the journaled inputs after the generation's watermark, so none is lost or applied twice. Lesson records live in `user://lessons.cfg`. Lesson runs never write run files.

## Rules

- Every GDScript warning is an error (`project.godot`); `@warning_ignore` is forbidden (ZERO-TOLERANCE-001).
- Static types everywhere, including loop variables (`for path: String in …`).
- The official GDScript style guide for 4.7.2 (ENG-STYLE-001): `snake_case` functions and variables, `_snake_case` private members, `PascalCase` classes and nodes, `CONSTANT_CASE` constants and enum values, tabs, and the documented declaration order (signals, enums, constants, static, exported, other and on-ready variables, then static functions, engine callbacks, overrides, public, private, inner classes). The bridge keeps godot-cpp naming; its registered methods are never renamed for style ([engineering standards](./engineering.md#where-the-styles-meet)).
- One owner per animated property: canonical projection for mechanical motion, `AnimationPlayer` for authored reactions, `Tween` for short transitions; animation and Tween callbacks never release, pay or complete anything (MOTION-001).
- One home per name: sprite paths in `PugoSprites`, colors in `PugoPalette`, sizes and control factories in `PugoTheme`, core codes and packed strides in `PugoIds`, cue names in `FeedbackRouter`. No literal paths or hex colors elsewhere in `src/`.
- Draw code skips work it cannot do: `BoardView` draws nothing before it has a Project and a positive scale, and never asks for a zero font size.
- Scene-tree nodes are freed with `queue_free()`; tests free what they add and the runner fails a suite that leaks orphan nodes.
- No Autoload singletons for match or project state; state belongs to explicit owners.
- Godot physics, navigation and rendered collisions never decide gameplay outcomes.
