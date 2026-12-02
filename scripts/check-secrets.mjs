#!/usr/bin/env node

/**
 * `pnpm secrets:check`: the pre-commit detect-secrets policy (same version,
 * baseline and exclusion) over every tracked file, so CI and pre-commit reach
 * the same verdict. The lockfile is excluded for its volume of integrity
 * hashes; `scripts/check-security.mjs` separately refuses credential-bearing
 * URLs and auth tokens in it.
 *
 * @see ../.pre-commit-config.yaml
 */

import { spawnSync } from "node:child_process";
import { pythonTool } from "./python-tools.mjs";
import { ROOT } from "./reports.mjs";

// Keep equal to the detect-secrets `exclude` in .pre-commit-config.yaml.
const EXCLUDE = /^(pnpm-lock\.yaml|\.secrets\.baseline)$/;

const tracked = spawnSync("git", ["ls-files", "-z"], {
  cwd: ROOT,
  encoding: "utf8",
});
if (tracked.status !== 0) {
  console.error(tracked.stderr);
  process.exit(1);
}
const files = tracked.stdout
  .split("\0")
  .filter((file) => file && !EXCLUDE.test(file));
const scan = spawnSync(
  pythonTool("detect-secrets-hook"),
  ["--baseline", ".secrets.baseline", ...files],
  { cwd: ROOT, stdio: "inherit" },
);
console.log(
  `PUGO_RESULT ${JSON.stringify({ kind: "secrets", files: files.length, passed: scan.status === 0 ? 1 : 0 })}`,
);
process.exitCode = scan.status === 0 ? 0 : 1;
