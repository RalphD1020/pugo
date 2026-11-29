# Godot conventions

See also: [testing](./testing.md), [tooling](./tooling.md), [assets](./assets.md), [invariants](../../spec/invariants.md)

## Runtime

Godot **4.7.2-stable** is authoritative (`scripts/godot-bin.mjs` refuses any other version). Point `GODOT_BIN` at the 4.7.2 console binary or put `godot` on PATH. Compatibility renderer everywhere (WEB-001); single-threaded Web export (WEB-003).

## Project layout

```text
game/
├── project.godot          main scene, warnings-as-errors, Compatibility, eggshell clear color
├── export_presets.cfg     canonical Web preset (committed; never invented by scripts)
├── assets/sprites/        the three ART-001 sprites + provenance
├── src/
│   ├── main/              entry scene
│   └── presentation/      read-only projection of committed state (sprites, palette, views)
├── tests/
│   ├── harness/           headless runner, TestCase, fail fixtures
│   ├── presentation/      suites
│   └── suite_manifest.json
├── tools/                 headless Godot tools (script load check)
└── scripts/               Node wrappers: godot.mjs, lint, export, serve, templates
```

Domain, application and platform-adapter layers arrive with their work packages (`src/domain`, `src/application`, `src/platform`), with the deterministic simulation in the portable core rather than in GDScript. Presentation never authorizes gameplay outcomes and never feeds simulation input except through admitted commands.

## Rules

- Every GDScript warning is an error (`project.godot`); `@warning_ignore` is forbidden (ZERO-TOLERANCE-001).
- Static types everywhere, including loop variables (`for path: String in …`).
- One home per name: sprite paths in `PugoSprites`, colors in `PugoPalette`. No literal paths or hex colors elsewhere in `src/`.
- Scene-tree nodes are freed with `queue_free()`; tests free what they add and the runner fails a suite that leaks orphan nodes.
- No Autoload singletons for match or project state; state belongs to explicit owners.
- Godot physics, navigation and rendered collisions never decide gameplay outcomes.
