// Behavioral tests for the fast feedback gate's pure mapping: parse git status,
// classify touched areas and plan the matching static checks. The orchestration
// (spawning the real checks) is qualified by running `pnpm check:changed`.
import assert from "node:assert/strict";
import { test } from "node:test";

import {
  changedFiles,
  planFor,
  touchedAreas,
} from "../../../scripts/check-changed.mjs";

test("changedFiles parses porcelain, renames and quoting", () => {
  const porcelain = [
    " M core/src/session.cpp",
    "?? game/src/app/new_screen.gd",
    "A  apps/web/src/app/page.tsx",
    'R  "old name.md" -> "docs/new name.md"',
    "",
    "xx",
  ].join("\n");
  assert.deepEqual(changedFiles(porcelain), [
    "core/src/session.cpp",
    "game/src/app/new_screen.gd",
    "apps/web/src/app/page.tsx",
    "docs/new name.md",
  ]);
  assert.deepEqual(changedFiles(undefined), []);
  assert.deepEqual(changedFiles(""), []);
});

test("touchedAreas classifies each first-party region", () => {
  assert.deepEqual([...touchedAreas(["core/src/session.cpp"])], ["core"]);
  assert.deepEqual(
    [...touchedAreas(["game/native/src/convert.cpp"])],
    ["bridge"],
  );
  assert.deepEqual(
    [...touchedAreas(["game/src/app/home_screen.gd"])],
    ["gdscript"],
  );
  assert.deepEqual([...touchedAreas(["apps/web/src/app/page.tsx"])], ["web"]);
  assert.deepEqual([...touchedAreas(["scripts/doctor.mjs"])], ["tooling"]);
  assert.deepEqual([...touchedAreas(["docs/reference/core.md"])], ["docs"]);
  assert.deepEqual([...touchedAreas(["README.md"])], ["docs"]);
  // Excluded: addons, generated, native .gd, impl docs, node_modules.
  assert.deepEqual([...touchedAreas([".impl/notes.md"])], []);
  assert.deepEqual([...touchedAreas(["game/addons/x/plugin.gd"])], []);
  assert.deepEqual([...touchedAreas(["apps/web/node_modules/x/i.js"])], []);
  // A broad change touches several areas.
  const many = touchedAreas(["core/src/a.cpp", "game/src/b.gd", "docs/x.md"]);
  assert.deepEqual([...many].sort(), ["core", "docs", "gdscript"]);
});

test("planFor always includes integrity and adds per-area steps", () => {
  const pnpm = { command: "node", prefix: ["pnpm.cjs"] };
  const names = (areas) => planFor(new Set(areas), pnpm).map(([name]) => name);

  assert.deepEqual(names([]), ["integrity"]);
  assert.deepEqual(names(["core"]), [
    "integrity",
    "core policy",
    "core format",
  ]);
  assert.deepEqual(names(["bridge"]), ["integrity", "bridge format"]);
  assert.deepEqual(names(["gdscript"]), [
    "integrity",
    "gdscript policy",
    "gdscript format",
    "gdscript lint",
  ]);
  assert.deepEqual(names(["web"]), [
    "integrity",
    "web lint",
    "web typecheck",
    "web format",
  ]);
  assert.deepEqual(names(["tooling"]), [
    "integrity",
    "harness tooling",
    "architecture",
  ]);
  assert.deepEqual(names(["docs"]), ["integrity", "docs", "markdown"]);

  // The web steps route through pnpm with a package filter.
  const web = planFor(new Set(["web"]), pnpm).find(([n]) => n === "web lint");
  assert.deepEqual(web[2], ["pnpm.cjs", "--filter", "@pugo/web", "lint"]);
});
