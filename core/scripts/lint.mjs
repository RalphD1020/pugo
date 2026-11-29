#!/usr/bin/env node

/**
 * Static source policy for @pugo/core (CORE-001). No compiler needed.
 *
 * Product code (src/, include/) is a pure deterministic kernel: no host
 * clock, randomness, threads, filesystem, console or environment access, no
 * Godot or provider headers, no fast-math or optimization pragmas. Those
 * belong to adapters in the shell, never to the core. Comments are ignored.
 *
 * @see ../../spec/invariants.md#core-001
 * @see ../../docs/reference/core.md
 */

import { existsSync, readFileSync, readdirSync } from "node:fs";
import { join, relative } from "node:path";
import { fileURLToPath } from "node:url";

const CORE_ROOT = join(fileURLToPath(new URL(".", import.meta.url)), "..");
const SOURCE = /\.(cpp|hpp|h|cc)$/;

const FORBIDDEN_HEADERS = [
  "chrono",
  "ctime",
  "time.h",
  "random",
  "thread",
  "future",
  "mutex",
  "filesystem",
  "fstream",
  "iostream",
  "cstdio",
  "stdio.h",
  "cstdlib",
  "stdlib.h",
];

const FORBIDDEN_TOKENS = [
  [
    /\b(rand|srand|time|clock|getenv|system)\s*\(/,
    "host clock, randomness or environment access",
  ],
  [
    /\bgodot\b|\bGodot\b/,
    "Godot dependency (the core never imports the engine)",
  ],
  [
    /#\s*pragma\s+(float_control|fp_contract|GCC\s+optimize|clang\s+fp)/,
    "floating-point or optimization pragma",
  ],
  [/__attribute__\s*\(\(\s*optimize/, "optimization attribute"],
];

function walk(dir, callback) {
  if (!existsSync(dir)) return;
  for (const entry of readdirSync(dir, { withFileTypes: true })) {
    const full = join(dir, entry.name);
    if (entry.isDirectory()) walk(full, callback);
    else if (SOURCE.test(entry.name)) callback(full);
  }
}

function code(line) {
  return line.replace(/\/\/.*$/, "").replace(/"(?:[^"\\]|\\.)*"/g, '""');
}

const errors = [];
let files = 0;
for (const dir of ["src", "include"]) {
  walk(join(CORE_ROOT, dir), (full) => {
    files++;
    const rel = relative(CORE_ROOT, full).replaceAll("\\", "/");
    readFileSync(full, "utf8")
      .split(/\r?\n/)
      .forEach((raw, index) => {
        const include = /^\s*#\s*include\s*<([^>]+)>/.exec(raw)?.[1];
        if (include && FORBIDDEN_HEADERS.includes(include)) {
          errors.push(
            `${rel}:${index + 1} <${include}> is forbidden in the core (CORE-001)`,
          );
        }
        if (/^\s*#\s*include\s*[<"][^>"]*godot/i.test(raw)) {
          errors.push(
            `${rel}:${index + 1} Godot header in the core (CORE-001)`,
          );
        }
        for (const [pattern, reason] of FORBIDDEN_TOKENS) {
          if (pattern.test(code(raw)))
            errors.push(`${rel}:${index + 1} ${reason} (CORE-001)`);
        }
      });
  });
}
if (files === 0) errors.push("no core sources found under src/ or include/");

if (errors.length > 0) {
  console.error(`\n${errors.length} core lint issue(s) found:\n`);
  for (const error of errors) console.error(`  - ${error}`);
  console.log(
    `PUGO_RESULT {"kind":"core-lint","failed":${errors.length},"passed":0}`,
  );
  process.exit(1);
}
console.log(`Core lint passed (${files} product sources).`);
console.log('PUGO_RESULT {"kind":"core-lint","failed":0,"passed":1}');
