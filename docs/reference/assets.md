# Assets

See also: [UX](../concepts/ux.md), [Godot conventions](./godot.md), [invariants](../../spec/invariants.md#art-001)

## The three sprites (ART-001)

Pugo, the egg and the primary marble are the only authored illustrations in the product. Everything else (Parts, gears, housings, auxiliary balls, flowers, UI icons) is procedural Godot geometry generated from canonical descriptors. No other raster file may exist under `game/` (feedback sounds are audio and live in `game/assets/audio/`, see [Feedback sounds](#feedback-sounds)); `game/scripts/lint.mjs` fails if one appears or if a registered sprite goes missing.

| Sprite | Path                                    | Size    | Role                                          |
| ------ | --------------------------------------- | ------- | --------------------------------------------- |
| Pugo   | `game/assets/sprites/pugo/pugo.png`     | 512×512 | mascot / character; app, export and site icon |
| Egg    | `game/assets/sprites/egg/egg.png`       | 408×510 | primary payload (master egg)                  |
| Marble | `game/assets/sprites/marble/marble.png` | 503×512 | primary payload (marble)                      |

Code reaches them only through `PugoSprites` (`game/src/presentation/sprites/pugo_sprites.gd`): `PugoSprites.texture(PugoSprites.EGG)`. Unregistered paths return null.

## Layout

```text
game/assets/sprites/
├── sprites.json            provenance: source file, size, sha256, silhouette, processing
└── <id>/<id>.png           one folder per sprite; Godot's <id>.png.import sits beside it
```

The `.import` files are committed (they pin import settings: lossless, mipmaps on, alpha border fix); the import cache `game/.godot` is not.

## Processing rules

Sources are transparent RGBA illustrations on a large canvas. Each was imported once by clearing near-invisible haze (alpha below 16/255), trimming to the silhouette, padding Pugo to a centred square, fixing alpha edges and Lanczos-resizing to a 512 px longest side. The egg is the exception: its silhouette is widened about 11% to the physics benchmark's exact 24 × 30 mm (4:5) and stored at 408×510, so the texture maps 1:1 onto the simulated egg. The result keeps every file under the 500 KB repository limit.

Payload textures are trimmed exactly to their silhouette, so presentation maps a payload's physical size onto the full texture bounds. Physical size, collision silhouette, pivot and mass belong to the simulation; the sprite never defines them, and art never adds deformation, extra motion or hitbox offsets.

## Feedback sounds

`game/assets/audio/<cue>.mp3` holds one original short cue per `FeedbackRouter` name: `press`, `count`, `release`, `catch`, `first_catch`, `crack`, `busy`, `charge`, `trapped` and `replaced`. Each was generated once with ElevenLabs Sound Effects (`eleven_text_to_sound_v3`) from a plain material description (soft wooden toy clicks, a felt-lined catch, a muted eggshell crack), imitating no existing game sound. `game/assets/audio/audio.json` records the model, each prompt and its generation ID.

Cues come only from committed core events (`FeedbackRouter.cues_for`), with fixed priority and at most three a frame. A catch-up frame plays none. `CuePlayer` plays them through a small voice pool, so a missing file is silence, never an error. To replace a cue, generate the new take, overwrite the file, update its `audio.json` entry, and run `pnpm game:import`.

## Replacing a sprite

Re-run the same processing on the new source, overwrite `<id>/<id>.png`, update its entry in `game/assets/sprites/sprites.json` (size, source sha256, silhouette), run `pnpm game:import`, and copy `pugo.png` to `apps/web/public/pugo.png` when the mascot changes. `game/tests/presentation/test_sprites.gd` and `apps/web/src/app/brand.test.ts` fail until every record agrees.
