#!/usr/bin/env node

/**
 * Static source-policy lint for @pugo/game. Does not invoke Godot import.
 *
 * Rules:
 * - WEB-001 Compatibility renderer; GDScript warnings never downgraded.
 * - WEB-003/004 committed Web export preset is present and valid.
 * - ZERO-TOLERANCE-001 no diagnostic-suppression marker in Godot sources.
 * - ART-001 the only raster images under game/ are the three registered
 *   sprites (Pugo, egg, marble); everything else is procedural Godot geometry.
 * - TEST-TRUTH-001 no release `assert()`, no vacuous or skipped assertions,
 *   tests keep Engine.time_scale == 1.
 * - Node tooling never hardcodes a machine Godot path or writes the class cache.
 * Comments are ignored; string literals are ignored unless a rule needs them.
 *
 * @see ../../spec/invariants.md
 * @see ../../docs/reference/godot.md
 */

import { existsSync, readFileSync, readdirSync } from "node:fs";
import { join, relative } from "node:path";
import { fileURLToPath } from "node:url";
import { webExportPresetProblems } from "../../scripts/godot-bin.mjs";
import { findSuppressions } from "../../scripts/suppression-tokens.mjs";

const GAME_ROOT = join(fileURLToPath(new URL(".", import.meta.url)), "..");
const SKIP_DIRS = new Set([".godot", "node_modules", "coverage"]);
const RASTER = /\.(png|jpe?g|webp|bmp|tga|svg|exr|hdr)$/i;
const REGISTERED_SPRITES = [
  "assets/sprites/pugo/pugo.png",
  "assets/sprites/egg/egg.png",
  "assets/sprites/marble/marble.png",
];
const errors = [];

function walk(dir, callback) {
  if (!existsSync(dir)) return;
  for (const entry of readdirSync(dir, { withFileTypes: true })) {
    if (SKIP_DIRS.has(entry.name)) continue;
    const full = join(dir, entry.name);
    // Godot never imports a directory holding .gdignore (game/native: the C++
    // bridge, its fetched godot-cpp and build trees), so its rules do not apply.
    if (entry.isDirectory() && existsSync(join(full, ".gdignore"))) continue;
    if (entry.isDirectory()) walk(full, callback);
    else callback(full, entry.name);
  }
}

function relPath(full) {
  return relative(GAME_ROOT, full).replaceAll("\\", "/");
}

function fail(message) {
  errors.push(message);
}

/**
 * Code portion of a GDScript line: `#` comments removed, and string literals
 * removed too unless `keepStrings`.
 */
function gdCode(line, keepStrings = false) {
  let out = "";
  let quote = null;
  for (let i = 0; i < line.length; i++) {
    const ch = line[i];
    if (quote) {
      if (ch === "\\") {
        if (keepStrings) out += ch + (line[i + 1] ?? "");
        i++;
        continue;
      }
      if (ch === quote) {
        quote = null;
        out += ch;
        continue;
      }
      if (keepStrings) out += ch;
      continue;
    }
    if (ch === "#") break;
    if (ch === '"' || ch === "'") {
      quote = ch;
      out += ch;
      continue;
    }
    out += ch;
  }
  return out;
}

function gdFiles(dir, callback) {
  walk(join(GAME_ROOT, dir), (full, name) => {
    if (name.endsWith(".gd")) callback(full, readFileSync(full, "utf8"));
  });
}

// --- project.godot (WEB-001, ZERO-TOLERANCE-001) ------------------------------
const project = readFileSync(join(GAME_ROOT, "project.godot"), "utf8");
if (!/renderer\/rendering_method="gl_compatibility"/.test(project)) {
  fail("project.godot must use Compatibility (gl_compatibility)");
}
if (!/renderer\/rendering_method\.mobile="gl_compatibility"/.test(project)) {
  fail("project.godot mobile renderer must stay Compatibility");
}
if (/"forward_plus"|"mobile"/.test(project)) {
  fail("project.godot must not select Forward+ or Mobile");
}
for (const line of project.split(/\r?\n/)) {
  const match = line.match(/^gdscript\/warnings\/([a-z0-9_]+)=([01])$/);
  if (match) {
    fail(
      `project.godot downgrades GDScript warning ${match[1]}; warnings are errors`,
    );
  }
}

// --- export preset (WEB-003 / WEB-004) ---------------------------------------
const presetsPath = join(GAME_ROOT, "export_presets.cfg");
if (!existsSync(presetsPath)) {
  fail("export_presets.cfg is required committed Web export configuration");
} else {
  for (const problem of webExportPresetProblems(
    readFileSync(presetsPath, "utf8"),
  )) {
    fail(problem);
  }
}

// --- ZERO-TOLERANCE-001 ------------------------------------------------------
walk(GAME_ROOT, (full, name) => {
  if (!/\.(gd|tscn|tres)$/.test(name)) return;
  for (const { marker, line } of findSuppressions(readFileSync(full, "utf8"))) {
    fail(`${relPath(full)}:${line} must not use ${marker}; fix the warning`);
  }
});

// --- ART-001 -----------------------------------------------------------------
const foundSprites = new Set();
walk(GAME_ROOT, (full, name) => {
  if (!RASTER.test(name)) return;
  const rel = relPath(full);
  if (REGISTERED_SPRITES.includes(rel)) {
    foundSprites.add(rel);
    return;
  }
  fail(
    `${rel} is a raster image; only the registered Pugo, egg and marble sprites are allowed (ART-001)`,
  );
});
for (const sprite of REGISTERED_SPRITES) {
  if (!foundSprites.has(sprite))
    fail(`missing registered sprite ${sprite} (ART-001)`);
}

// --- TEST-TRUTH-001 ----------------------------------------------------------
gdFiles("src", (full, text) => {
  text.split(/\r?\n/).forEach((line, i) => {
    if (/\bassert\s*\(/.test(gdCode(line))) {
      fail(
        `${relPath(full)}:${i + 1} release code must not use assert(); fail explicitly`,
      );
    }
  });
});
gdFiles("tests", (full, text) => {
  const rel = relPath(full);
  if (rel.startsWith("tests/harness/")) return;
  text.split(/\r?\n/).forEach((raw, i) => {
    const code = gdCode(raw);
    if (/assert_true\(\s*true\b|assert_false\(\s*false\b/.test(code)) {
      fail(`${rel}:${i + 1} vacuous tautological assertion`);
    }
    if (/^\s*#\s*assert_/.test(raw)) {
      fail(`${rel}:${i + 1} commented-out assertion`);
    }
    if (/^\s*func\s+(skip_|xtest_|_test_)/.test(code)) {
      fail(`${rel}:${i + 1} skipped test`);
    }
    if (/Engine\.time_scale\s*=(?!=)/.test(code)) {
      fail(`${rel}:${i + 1} tests must keep Engine.time_scale == 1`);
    }
  });
});

// --- Node tooling ------------------------------------------------------------
walk(join(GAME_ROOT, "scripts"), (full, name) => {
  if (!name.endsWith(".mjs") || name === "lint.mjs") return;
  const text = readFileSync(full, "utf8");
  const code = text
    .split(/\r?\n/)
    .filter((line) => !/^\s*(\/\/|\*|\/\*)/.test(line))
    .join("\n");
  if (code.includes("global_script_class_cache")) {
    fail(`${relPath(full)} must not generate Godot class cache`);
  }
  if (/[A-Za-z]:\\\\?[\w ]+\\\\?Godot|\/Applications\/Godot/.test(text)) {
    fail(`${relPath(full)} must not hardcode a machine Godot path`);
  }
});

if (errors.length > 0) {
  console.error(`\n${errors.length} game lint issue(s) found:\n`);
  for (const error of errors) console.error(`  - ${error}`);
  console.log(
    `PUGO_RESULT {"kind":"game-lint","failed":${errors.length},"passed":0}`,
  );
  process.exit(1);
}

console.log("Game lint passed.");
console.log('PUGO_RESULT {"kind":"game-lint","failed":0,"passed":1}');
