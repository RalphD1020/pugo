#!/usr/bin/env node

/**
 * COVERAGE-001 structural manifest for GDScript.
 *
 * GDScript has no CI-friendly line/branch collector yet, so this enforces the
 * structural half until W00 proves a real one: every authored `class_name`
 * under `src/` is referenced by at least one test, every `test_*.gd` file is
 * registered in `tests/suite_manifest.json` (an unregistered suite never runs),
 * and the in-scope source count cannot shrink silently. All of `src/` is in
 * scope; nothing is exempt.
 *
 * Usage: node game/scripts/check-coverage-manifest.mjs
 *
 * @see ../../docs/reference/testing.md
 */

import { readdirSync, readFileSync } from "node:fs";
import { join, relative, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const GAME_ROOT = resolve(fileURLToPath(import.meta.url), "../..");
const SRC = join(GAME_ROOT, "src");
const TESTS = join(GAME_ROOT, "tests");

/**
 * Lower bound on in-scope sources. Raise it when the product grows; lowering
 * it is the explicit act of removing code from covered scope.
 */
const MINIMUM_SOURCE_FILES = 23;

function walk(dir, acc = []) {
  for (const entry of readdirSync(dir, { withFileTypes: true })) {
    const full = join(dir, entry.name);
    if (entry.isDirectory()) walk(full, acc);
    else if (entry.isFile() && full.endsWith(".gd")) acc.push(full);
  }
  return acc;
}

function rel(root, full) {
  return relative(root, full).replaceAll("\\", "/");
}

const failures = [];
const sources = walk(SRC);
const testFiles = walk(TESTS).filter(
  (full) => !rel(TESTS, full).startsWith("harness/"),
);
const testContent = testFiles.map((f) => readFileSync(f, "utf8")).join("\n");

const unreferenced = [];
for (const full of sources) {
  const match = readFileSync(full, "utf8").match(/^class_name\s+(\w+)/m);
  if (!match) {
    failures.push(
      `COVERAGE-001 FAIL: src/${rel(SRC, full)} declares no class_name, so no test can reference it`,
    );
  } else if (!testContent.includes(match[1])) {
    unreferenced.push(`src/${rel(SRC, full)} (${match[1]})`);
  }
}
if (unreferenced.length > 0) {
  failures.push(
    `COVERAGE-001 FAIL: ${unreferenced.length} source class(es) not referenced by any test:\n` +
      unreferenced.map((line) => `  - ${line}`).join("\n"),
  );
}

const manifest = JSON.parse(
  readFileSync(join(TESTS, "suite_manifest.json"), "utf8"),
);
const registered = new Set(manifest.suites.map((suite) => suite.path));
const unregistered = testFiles
  .filter((full) => /\/test_[\w]+\.gd$/.test(full.replaceAll("\\", "/")))
  .map((full) => `res://tests/${rel(TESTS, full)}`)
  .filter((path) => !registered.has(path));
if (unregistered.length > 0) {
  failures.push(
    `COVERAGE-001 FAIL: ${unregistered.length} test file(s) not registered in tests/suite_manifest.json:\n` +
      unregistered.map((path) => `  - ${path}`).join("\n"),
  );
}

if (sources.length < MINIMUM_SOURCE_FILES) {
  failures.push(
    `COVERAGE-001 FAIL: ${sources.length} source file(s), below the floor of ${MINIMUM_SOURCE_FILES}. ` +
      `If production code was genuinely deleted, lower MINIMUM_SOURCE_FILES in the same change.`,
  );
}

if (failures.length > 0) {
  for (const failure of failures) console.error(failure);
  console.log(
    `PUGO_RESULT {"kind":"gdscript-coverage-manifest","status":"FAIL","failed":${failures.length},"passed":0}`,
  );
  process.exit(1);
}

console.log(
  `COVERAGE-001 GDScript manifest: ${sources.length} source file(s) referenced by tests (floor ${MINIMUM_SOURCE_FILES}), ${registered.size} suite(s) registered.`,
);
console.log(
  `PUGO_RESULT ${JSON.stringify({
    kind: "gdscript-coverage-manifest",
    status: "PASS",
    source_files: sources.length,
    floor: MINIMUM_SOURCE_FILES,
    suites: registered.size,
    failed: 0,
    passed: 1,
  })}`,
);
