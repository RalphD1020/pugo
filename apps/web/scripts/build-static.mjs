#!/usr/bin/env node

/**
 * `next build` with STATIC_EXPORT=true, run through Node itself so it behaves
 * the same on every OS (no shell variable syntax, no .bin shim resolution).
 *
 * @see ../next.config.ts
 */

import { spawnSync } from "node:child_process";
import { createRequire } from "node:module";
import { dirname, join } from "node:path";

const require = createRequire(import.meta.url);
const nextCli = join(
  dirname(require.resolve("next/package.json")),
  "dist",
  "bin",
  "next",
);

const result = spawnSync(process.execPath, [nextCli, "build"], {
  stdio: "inherit",
  env: { ...process.env, STATIC_EXPORT: "true" },
});

if (result.error) {
  console.error(
    `build:static could not start next build: ${result.error.message}`,
  );
  process.exit(1);
}
process.exit(result.status ?? 1);
