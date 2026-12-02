#!/usr/bin/env node

/**
 * Repository integrity: merge markers, large files, case-conflicting paths and
 * diagnostic-suppression markers (ZERO-TOLERANCE-001). Scans tracked files and
 * untracked files that are not ignored, so new work is checked before it is
 * added.
 *
 * @see ../docs/architecture/SECURITY.md
 * @see ../spec/invariants.md#zero-tolerance-001
 */

import { spawnSync } from "node:child_process";
import { readFileSync, statSync } from "node:fs";
import { resolve } from "node:path";
import { findSuppressions, isScannedPath } from "./suppression-tokens.mjs";

const ROOT = resolve(import.meta.dirname, "..");
const MAX_BYTES = 500 * 1024;
// Binary files are size-checked but never scanned for conflict markers: a
// compressed PNG can contain those bytes by chance.
const BINARY = /\.(png|webp|jpg|jpeg|ogg|wav|mp3|ttf|otf|woff2?|ico)$/i;
const errors = [];

const listed = spawnSync(
  "git",
  ["ls-files", "-z", "--cached", "--others", "--exclude-standard"],
  { cwd: ROOT, encoding: "utf-8" },
);

if (listed.status !== 0) {
  console.error("integrity:check failed — git ls-files");
  process.exit(listed.status ?? 1);
}

const files = [...new Set(listed.stdout.split("\0").filter(Boolean))];
const lowerMap = new Map();
let suppressions = 0;

for (const file of files) {
  const lower = file.toLowerCase();
  const existing = lowerMap.get(lower);
  if (existing && existing !== file) {
    errors.push(`case-conflict: ${existing} vs ${file}`);
  } else {
    lowerMap.set(lower, file);
  }

  let stats;
  try {
    stats = statSync(resolve(ROOT, file));
  } catch (error) {
    // A staged deletion lists a path with nothing on disk to scan; anything
    // else (permissions, a broken symlink) is an unreadable file, and an
    // incomplete scan must fail closed rather than silently pass.
    if (error?.code === "ENOENT") continue;
    errors.push(`unreadable (${error?.code ?? "error"}): ${file}`);
    continue;
  }
  if (stats.size > MAX_BYTES) {
    errors.push(
      `large-file (${Math.ceil(stats.size / 1024)} KB > 500 KB): ${file}`,
    );
  }

  if (stats.size === 0 || stats.size > 5 * 1024 * 1024 || BINARY.test(file))
    continue;
  let content;
  try {
    content = readFileSync(resolve(ROOT, file), "utf-8");
  } catch (error) {
    errors.push(`unreadable (${error?.code ?? "error"}): ${file}`);
    continue;
  }
  const startMarker = `<${"<<<<<<"}`;
  const endMarker = `>${">>>>>>"}`;
  if (content.includes(startMarker) || content.includes(endMarker)) {
    errors.push(`merge-conflict marker: ${file}`);
  }
  if (isScannedPath(file)) {
    for (const { marker, line } of findSuppressions(content)) {
      suppressions++;
      errors.push(`suppression marker ${marker}: ${file}:${line}`);
    }
  }
}

if (errors.length > 0) {
  console.error(`\n${errors.length} integrity issue(s) found:\n`);
  for (const error of errors) console.error(`  - ${error}`);
  console.log(
    `PUGO_RESULT {"kind":"integrity-check","files":${files.length},"suppressions":${suppressions},"failed":${errors.length},"passed":0}`,
  );
  process.exit(1);
}

console.log(`Integrity check passed (${files.length} files).`);
console.log(
  `PUGO_RESULT {"kind":"integrity-check","files":${files.length},"suppressions":0,"failed":0,"passed":1}`,
);
