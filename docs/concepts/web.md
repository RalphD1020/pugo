# Web gateway

See also: [security](../architecture/SECURITY.md), [UX](./ux.md), [monorepo](../architecture/monorepo.md), [invariants](../../spec/invariants.md#web-005)

`@pugo/web` (`apps/web`) is the front door: a static Next.js App Router site with Home, How to play, About and `/play`. It serves the Godot Web export from our own origin and, from W07 on, hosts the account portal and versioned API. It never runs the game's rules.

## Pages

| Route          | Content                                                                                                                      |
| -------------- | ---------------------------------------------------------------------------------------------------------------------------- |
| `/`            | Paper hero with the Pugo mascot and one primary action ("Play Pugo"), the product loop in six steps, and the community stubs |
| `/how-to-play` | The first-run loop in plain language (Start, Place, Connect, Watch, Undo)                                                    |
| `/about`       | What Pugo is and what this release contains                                                                                  |
| `/play`        | Resolves where the game is and goes there                                                                                    |

All copy, paths and metadata colors live in `apps/web/src/content/site.ts`; all styles live in `apps/web/src/app/globals.css` as semantic classes (Tailwind is the engine, not the authoring surface).

## Play admission (WEB-004, WEB-005)

`pnpm game:export:web` writes `dist/game/web/`; `pnpm game:stage:web` copies it into `apps/web/public/game/`. When staged, `/play` redirects to `/game/index.html` (a redirect, not a rewrite, so the engine's relative files resolve and the path-scoped CSP applies). Otherwise `/play` falls back to the itch.io page, then the local Godot serve, then a "not published" page. The decision lives only in `apps/web/src/config/runtimeConfig.ts`.

## Community stubs (WEB-006)

Discord (`NEXT_PUBLIC_COMMUNITY_URL`) and Patreon (`NEXT_PUBLIC_SUPPORT_URL`) render as inert, announced "Coming later" buttons until configured with an https URL; then they open in a new tab and say so. The itch.io link (`NEXT_PUBLIC_PLAY_URL`) sits beside them as a secondary home.

## Mascot

The header and hero show the shipped game sprite. `apps/web/public/pugo.png` is a byte-identical copy of `game/assets/sprites/pugo/pugo.png`, held together by `apps/web/src/app/brand.test.ts`; it is also the favicon and the web-manifest icon.
