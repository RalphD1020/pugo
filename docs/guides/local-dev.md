# Local development

See also: [tooling](../reference/tooling.md), [Godot conventions](../reference/godot.md), [monorepo](../architecture/monorepo.md)

## Prerequisites

- Node ≥ 20.9 and pnpm 10.18 (`packageManager` in `package.json`)
- Godot **4.7.2-stable**. Set `GODOT_BIN` to the console binary (Windows: `Godot_v4.7.2-stable_win64_console.exe`) or put `godot` on PATH
- Python with `pre-commit` (hooks) and `detect-secrets`
- C++ toolchain per [ADR 0001](../architecture/decisions/0001-toolchain.md): Visual Studio 2026 Build Tools (C++ workload), LLVM 23 on PATH (or `LLVM_ROOT`), CMake, Ninja, and emsdk with Emscripten 4.0.20 activated and `EMSDK` set. Open a new terminal after installing so PATH and the variables apply

## First run

```bash
pnpm install
pre-commit install
pnpm game:import      # first Godot import scan
pnpm check            # static gate
pnpm test             # behavior
```

## Everyday loop

```bash
pnpm dev:web                      # site at http://localhost:3000
pnpm --filter @pugo/game test     # Godot suites only
pnpm --filter @pugo/core test     # C++ native + Wasm suites and digest parity
pnpm --filter @pugo/web test      # web suites + coverage only
```

Open `game/project.godot` in the Godot 4.7.2 editor to work on scenes.

## Playing the Web build locally

```bash
pnpm game:export:templates   # once per machine
pnpm game:export:web         # dist/game/web/
pnpm dev                     # site :3000 and the raw export at http://127.0.0.1:8060/
pnpm game:stage:web          # optional: serve it from the site at /play
```

## Recovery

`pnpm kill` frees stuck dev ports. `pnpm clean` removes generated output (`.reports`, `.turbo`, `.next`, `dist`, `game/.godot`, coverage); the next import regenerates the Godot cache. `pnpm reinstall` also removes `node_modules` and reinstalls from the lockfile.
