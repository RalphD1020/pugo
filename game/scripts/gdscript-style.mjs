#!/usr/bin/env node

/**
 * GDScript style gates (ENG-STYLE-001) with the pinned gdtoolkit:
 *
 *   format         gdformat every first-party script (mutates)
 *   format:check   gdformat --check (never mutates)
 *   lint           gdlint with game/gdlintrc
 *
 * First-party scripts are every `.gd` under game/ except the Godot cache,
 * the native bridge tree and third-party addons. The Godot parser
 * (`godot.mjs scripts:check`) stays the authority for syntax and types.
 *
 * @see ../../docs/reference/godot.md
 * @see ../gdlintrc
 */

import { spawnSync } from "node:child_process";
import { existsSync, readdirSync } from "node:fs";
import { join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { pythonTool } from "../../scripts/python-tools.mjs";

const GAME_ROOT = resolve(fileURLToPath(new URL("..", import.meta.url)));
const SKIP = new Set([
  ".godot",
  "native",
  "addons",
  "node_modules",
  ".gd-tools",
]);

export function firstPartyScripts(dir = GAME_ROOT) {
  const found = [];
  if (!existsSync(dir)) return found;
  for (const entry of readdirSync(dir, { withFileTypes: true })) {
    if (SKIP.has(entry.name)) continue;
    const full = join(dir, entry.name);
    if (entry.isDirectory()) found.push(...firstPartyScripts(full));
    else if (entry.name.endsWith(".gd")) found.push(full);
  }
  return found.sort();
}

function run(tool, args) {
  const result = spawnSync(pythonTool(tool), args, {
    cwd: GAME_ROOT,
    encoding: "utf8",
    maxBuffer: 64 * 1024 * 1024,
  });
  process.stdout.write(result.stdout ?? "");
  process.stderr.write(result.stderr ?? "");
  if (result.error) throw result.error;
  return result.status;
}

const commands = {
  format: (files) => run("gdformat", files),
  "format:check": (files) => run("gdformat", ["--check", ...files]),
  lint: (files) => run("gdlint", files),
};

if (
  process.argv[1] &&
  resolve(process.argv[1]) === fileURLToPath(import.meta.url)
) {
  const command = process.argv[2];
  try {
    if (!commands[command])
      throw new Error(`Unknown command: ${command ?? "(none)"}`);
    const files = firstPartyScripts();
    if (files.length === 0)
      throw new Error("no first-party GDScript files found");
    const status = commands[command](files);
    console.log(
      `PUGO_RESULT ${JSON.stringify({ kind: `gdscript-${command}`, files: files.length, failed: status === 0 ? 0 : 1, passed: status === 0 ? 1 : 0 })}`,
    );
    process.exit(status === 0 ? 0 : 1);
  } catch (error) {
    console.error(error instanceof Error ? error.message : error);
    process.exit(1);
  }
}
