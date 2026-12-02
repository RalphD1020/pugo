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

## Environments

Pugo is one application in every environment ([ENV-001](../../spec/invariants.md#env-001)). Configuration decides which service implementations it uses; rules and code do not change.

| Environment               | `APP_ENV`   | `SERVICE_MODE` | Status                |
| ------------------------- | ----------- | -------------- | --------------------- |
| Local development and E2E | development | stub           | in use                |
| Local integration testing | development | integrated     | when providers arrive |
| Hosted development        | development | integrated     | later                 |
| Vercel Preview            | preview     | integrated     | later                 |
| Staging                   | staging     | integrated     | later                 |
| Production                | production  | integrated     | later                 |

`NODE_ENV` keeps its Next.js meaning and is never used for deployment behavior. `src/config/environment.ts` is the only reader of `APP_ENV`, `SERVICE_MODE` and Vercel's `VERCEL_TARGET_ENV`. `next.config.ts` resolves it at build and startup, so a hosted build in stub mode fails. Environment files follow Next.js loading: `.env.example` and `.env.test` are committed and secret-free, while `.env.local`, `.env.test.local` and `.vercel/` are ignored. Deployed values live in Vercel's environment settings. Staging will use a Vercel custom environment, or a branch-scoped Preview configuration if the plan lacks one.

A stub models Pugo's own use of a service, never a provider's whole API. Stubs must exercise real outcomes such as duplicates, conflicts, missing data, expired guest sessions and persistence failures. They prove Pugo's behavior, not the provider's, so integrated contract tests are still required when a provider arrives. When databases arrive, the official Supabase local stack and versioned migrations are used, not an emulator. Offline play (local Projects, guest runs) is a player feature, not a development stub, and its results stay unverified.

Server code is request-driven: it never relies on process memory, server-local files, ordered or exactly-once delivery, or client time. The deterministic core takes no environment input, so every environment produces identical digests for the same Project and ruleset.

## Community stubs (WEB-006)

Discord (`NEXT_PUBLIC_COMMUNITY_URL`) and Patreon (`NEXT_PUBLIC_SUPPORT_URL`) render as inert, announced "Coming later" buttons until configured with an https URL; then they open in a new tab and say so. The itch.io link (`NEXT_PUBLIC_PLAY_URL`) sits beside them as a secondary home.

## Mascot

The header and hero show the shipped game sprite. `apps/web/public/pugo.png` is a byte-identical copy of `game/assets/sprites/pugo/pugo.png`, held together by `apps/web/src/app/brand.test.ts`; it is also the favicon and the web-manifest icon.
