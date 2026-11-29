# Security

See also: [web](../concepts/web.md), [tooling](../reference/tooling.md), [invariants](../../spec/invariants.md)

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
