# Security

See also: [web](../concepts/web.md), [tooling](../reference/tooling.md), [invariants](../../spec/invariants.md)

## Reporting a vulnerability

Report suspected vulnerabilities privately through the repository's GitHub security advisories ("Report a vulnerability"), never in a public issue. Include the affected component, reproduction steps and impact. Imported data, saves, bridge inputs and any future network request are treated as untrusted ([PROD-001](../../spec/invariants.md#prod-001)).

## Repository hygiene

- Secrets are never committed. `.env`, `.env*.local`, `*.pem` and Godot export credentials are gitignored; only `apps/web/.env.example` (names, no values) is tracked.
- `pnpm security:check` (`scripts/check-security.mjs`) fails on a missing required `.gitignore` entry, a tracked env file or PEM, private-key material, or an AWS key pattern.
- `pnpm integrity:check` (`scripts/check-integrity.mjs`) fails on merge-conflict markers, case-conflicting paths, or any tracked file over 500 KB.
- The pre-commit hooks (`.pre-commit-config.yaml`) run the same pnpm scripts as CI plus `detect-secrets` and `detect-private-key`, so local and CI flags cannot drift.

## Site headers

`apps/web/next.config.ts` sets one site-wide policy (no `'unsafe-eval'`, no framing in either direction, `nosniff`, HSTS, a strict referrer and permissions policy). The staged Godot export under `/game/*` gets a path-scoped policy that adds only what the engine needs: `'wasm-unsafe-eval'` for WebAssembly and `worker-src blob:` for the audio worklet. The site-wide policy is never widened to cover one directory.

The export is single-threaded (WEB-003), so no COOP/COEP isolation headers are required and the game can be served next to ordinary pages.

## Deployment configuration

Only `apps/web/src/config/runtimeConfig.ts` reads `NEXT_PUBLIC_*`. Public destinations must be https; anything else is treated as unconfigured (WEB-005, WEB-006). Provider credentials (accounts, storage, analytics, payments) do not exist before their work packages and are never placed in client bundles or fixtures.

## Player data and analytics

Pugo keeps four kinds of data apart: game state (authoritative), player statistics (derived, always available locally), product analytics (optional) and engineering diagnostics. The simulation core has no analytics dependency, and the game works with every provider absent ([ANALYTICS-001](../../spec/invariants.md#analytics-001)).

- Product analytics are off until the player opts in. `ProductAnalytics` accepts only allowlisted event names with typed properties; string properties must be catalog identifiers, so player text such as world names can never be sent. Revoking consent clears anything pending. Local builds deliver only to a bounded in-memory development sink; no network adapter, SDK or key exists until the hosted work packages.
- Never exported through ordinary telemetry: project names, custom designs, blueprints, checkpoints, message or calculator contents, typed or clipboard text, keystrokes, credentials, email or external usernames, or activity outside Pugo.
- Clients may label evidence only as client-observed or local canonical; only a trusted server may mark an outcome as server-verified.
- Interfaces and exports receive purpose-built projections of game state, never internal objects. Anything shipped to a client is inspectable, so hidden fields are not a security boundary; rewards and permissions are validated by the trusted backend once it exists.
