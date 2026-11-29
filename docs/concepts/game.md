# Pugo — concept index

See also: [UX](./ux.md), [web](./web.md), [assets](../reference/assets.md), [invariants](../../spec/invariants.md)

Pugo is a cozy interactive desktop machine builder: a side-on 2D grid box of recognizable, reusable pieces that move objects, compute simple values and react to permitted inputs. **The player's machine is the companion; Pugo the quail is its signature character, not a pet that needs care.** A project can be a toy, a small personal instrument (a clock, a clicker, a focus timer), or both.

## Loop

**Arrange → Connect → Decorate → Preview → Use / Watch → Collect.** No technical knowledge is needed to enjoy any normal piece; engineering detail is inspectable, never compulsory.

## Vocabulary

| Term      | Meaning                                                                                                             |
| --------- | ------------------------------------------------------------------------------------------------------------------- |
| Part      | Independently placeable mechanical or functional primitive with finite geometry and typed mating sites              |
| Component | Configured assembly with a named function and interfaces; official or player-made; not a separate simulation entity |
| Assembly  | Connected construction of Parts, Assemblies and Components                                                          |
| Device    | Player-facing named composition in a project (clock, clicker, garden); may share mechanisms. Never "Invention"      |
| Project   | One saved board: its Devices, shared mechanisms, one run                                                            |
| Toolkit   | The player's saved reusable selections                                                                              |

## Fixed product decisions

- One primary egg or marble renews all sustained powered motion. Manual-only toys are valid; nothing runs on a hidden free power source.
- Machine time is simulated ticks only; the host clock never enters machine logic.
- One deterministic simulation; Godot presents committed state and never decides outcomes.
- An egg can crack. That fails a journey, not the run: the egg is replaced and the rest of the machine keeps going.
- Only three authored illustrations exist: Pugo, the egg and the marble (ART-001). Everything else is procedural miniature-toy geometry ([UX](./ux.md#game-art-direction)).
- First release (MVP-0): free, itch.io browser build, desktop and mobile browsers both mandatory. No login wall, tutorial wall or payment.

## Starter Devices (MVP-0 slice)

Little Clicker, Little Journey, Morning Clock and Little Bloom, plus an optional focus timer, are built in that order, each through command → validated state → simulation tick → Godot projection → local save → reopen before the next begins.

Detailed contracts are promoted into `spec/` and the docs here as each work package is accepted.
