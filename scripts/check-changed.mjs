#!/usr/bin/env node

/**
 * Fast feedback gate: run only the static checks that cover the files changed
 * since HEAD (staged, unstaged and untracked-not-ignored). It never compiles
 * C++, imports Godot, or runs behaviour suites — those belong to `pnpm check`
 * and `pnpm test`. This is what the agent stop hook runs; keep it fast.
 *
 * Mapping (an area contributes its steps when any of its files changed):
 *   core/**.{cpp,hpp}        core C++ policy + clang-format check
 *   game/native/src/**       bridge clang-format check
 *   game/**.gd (first-party) gdscript policy + gdformat/gdlint check
 *   apps/web/**              web eslint + typecheck + prettier check
 *   scripts|packages/**      harness tooling tests + architecture check
 *   **.md under doc roots    docs:check + markdownlint
 * Integrity (merge markers, large files, suppression markers) always runs.
 *
 * @see ./check.mjs
 * @see ../docs/reference/tooling.md
 */

import { spawnSync } from "node:child_process";
import { cliIfInvoked } from "./agent-hooks/io.mjs";
import { resolvePnpm } from "./godot-bin.mjs";
import { ROOT, runEchoed } from "./reports.mjs";

const PNPM = resolvePnpm();

/** Changed, forward-slash, repo-relative paths from `git status --porcelain`. */
export function changedFiles(porcelain) {
  const files = new Set();
  for (const raw of String(porcelain ?? "").split(/\r?\n/)) {
    const line = raw.replace(/\r$/, "");
    if (line.length < 4) continue;
    // Porcelain v1: "XY <path>" or "XY <old> -> <new>" for renames/copies.
    const body = line.slice(3).trim();
    const path = body.includes(" -> ") ? body.split(" -> ")[1] : body;
    const clean = path.replace(/^"(.*)"$/, "$1").replaceAll("\\", "/");
    if (clean) files.add(clean);
  }
  return [...files];
}

const DOC_ROOT =
  /^(docs|spec|examples|core|game|apps\/web|scripts|packages)\/.*\.md$|^[^/]+\.md$/;

/** The set of touched areas for a list of repo-relative paths. */
export function touchedAreas(files) {
  const areas = new Set();
  for (const file of files) {
    if (/^core\/(src|include|tests)\/.+\.(cpp|hpp)$/.test(file))
      areas.add("core");
    if (/^game\/native\/src\/.+\.(cpp|hpp)$/.test(file)) areas.add("bridge");
    if (/^game\/(?!native\/|addons\/|\.godot\/).+\.gd$/.test(file))
      areas.add("gdscript");
    if (/^apps\/web\/(?!node_modules\/|\.next\/).+/.test(file))
      areas.add("web");
    if (/^(scripts|packages)\/.+/.test(file)) areas.add("tooling");
    if (DOC_ROOT.test(file) && !/^\.impl\//.test(file)) areas.add("docs");
  }
  return areas;
}

/** `[name, command, args]` steps for the touched areas; integrity always runs. */
export function planFor(areas, pnpm = PNPM) {
  const node = process.execPath;
  const steps = [["integrity", node, ["scripts/check-integrity.mjs"]]];
  if (areas.has("core")) {
    steps.push(["core policy", node, ["core/scripts/lint.mjs"]]);
    steps.push([
      "core format",
      node,
      ["core/scripts/core.mjs", "format:check"],
    ]);
  }
  if (areas.has("bridge")) {
    steps.push([
      "bridge format",
      node,
      ["game/scripts/native.mjs", "format:check"],
    ]);
  }
  if (areas.has("gdscript")) {
    steps.push(["gdscript policy", node, ["game/scripts/lint.mjs"]]);
    steps.push([
      "gdscript format",
      node,
      ["game/scripts/gdscript-style.mjs", "format:check"],
    ]);
    steps.push([
      "gdscript lint",
      node,
      ["game/scripts/gdscript-style.mjs", "lint"],
    ]);
  }
  if (areas.has("web")) {
    steps.push([
      "web lint",
      pnpm.command,
      [...pnpm.prefix, "--filter", "@pugo/web", "lint"],
    ]);
    steps.push([
      "web typecheck",
      pnpm.command,
      [...pnpm.prefix, "--filter", "@pugo/web", "typecheck"],
    ]);
    steps.push([
      "web format",
      pnpm.command,
      [...pnpm.prefix, "--filter", "@pugo/web", "format:check"],
    ]);
  }
  if (areas.has("tooling")) {
    steps.push([
      "harness tooling",
      pnpm.command,
      [...pnpm.prefix, "--filter", "@pugo/harness", "test:tooling"],
    ]);
    steps.push(["architecture", node, ["scripts/check-architecture.mjs"]]);
  }
  if (areas.has("docs")) {
    steps.push(["docs", node, ["scripts/docs-check.mjs"]]);
    steps.push([
      "markdown",
      pnpm.command,
      [...pnpm.prefix, "exec", "markdownlint-cli2"],
    ]);
  }
  return steps;
}

function gitPorcelain() {
  const result = spawnSync(
    "git",
    ["status", "--porcelain", "--untracked-files=all"],
    { cwd: ROOT, encoding: "utf8" },
  );
  if (result.status !== 0) {
    throw new Error(`git status failed: ${result.stderr ?? ""}`.trim());
  }
  return result.stdout ?? "";
}

export function checkChangedMain() {
  const files = changedFiles(gitPorcelain());
  const areas = touchedAreas(files);
  const steps = planFor(areas);
  const lines = [
    `check:changed — ${files.length} changed file(s), areas: ${[...areas].sort().join(", ") || "none"}`,
  ];
  let failed = 0;
  for (const [name, command, args] of steps) {
    lines.push(`\n--- ${name} ---`);
    console.log(lines.at(-1));
    const status = runEchoed(command, args);
    if (status !== 0) failed++;
  }
  const result = {
    kind: "check-changed",
    changed: files.length,
    areas: [...areas].sort(),
    steps: steps.length,
    failed,
    passed: failed === 0 ? 1 : 0,
  };
  return {
    output: `PUGO_RESULT ${JSON.stringify(result)}`,
    exitCode: failed === 0 ? 0 : 1,
  };
}

cliIfInvoked(import.meta.url, () => checkChangedMain());
