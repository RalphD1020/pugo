#!/usr/bin/env node

/**
 * Repo-local pinned Python tools (gdtoolkit, gd-tools) for the GDScript gates.
 *
 *   node scripts/python-tools.mjs install   create .tools/python-venv from
 *                                           scripts/python/requirements.txt
 *
 * Only `install` downloads; gates and `pnpm doctor` only resolve and report,
 * failing closed with the install instruction (ENG-TOOLCHAIN-001).
 *
 * @see ../docs/reference/tooling.md
 * @see ./python/requirements.txt
 */

import { spawnSync } from "node:child_process";
import { existsSync, readFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = resolve(fileURLToPath(new URL("..", import.meta.url)));
export const VENV = join(ROOT, ".tools", "python-venv");
export const REQUIREMENTS = join(ROOT, "scripts", "python", "requirements.txt");
const BIN =
  process.platform === "win32" ? join(VENV, "Scripts") : join(VENV, "bin");
const EXE = process.platform === "win32" ? ".exe" : "";

/** The pinned version of `name` in the requirements file. */
export function pinnedVersion(name) {
  const prefix = `${name.toLowerCase()}==`;
  const line = readFileSync(REQUIREMENTS, "utf8")
    .split(/\r?\n/)
    .find((entry) => entry.toLowerCase().startsWith(prefix));
  return line ? /^[^=]+==([^\s\\;]+)/.exec(line)[1] : null;
}

/** Absolute path of a console script in the venv; throws when not installed. */
export function pythonTool(name) {
  const tool = join(BIN, `${name}${EXE}`);
  if (!existsSync(tool)) {
    throw new Error(
      `${name} is not installed. Run \`pnpm tools:python\` (creates .tools/python-venv from scripts/python/requirements.txt).`,
    );
  }
  return tool;
}

/** `{ tool, expected, actual, ok }` for a pinned tool, without installing. */
export function toolStatus(name, versionArgs = ["--version"]) {
  const expected = pinnedVersion(
    name === "gd-tools"
      ? "gd-tools-cli"
      : name === "gdformat" || name === "gdlint"
        ? "gdtoolkit"
        : name,
  );
  let actual = null;
  try {
    const result = spawnSync(pythonTool(name), versionArgs, {
      encoding: "utf8",
    });
    actual =
      /(\d+\.\d+\.\d+)/.exec(`${result.stdout}${result.stderr}`)?.[1] ?? null;
  } catch {
    actual = null;
  }
  return {
    tool: name,
    expected,
    actual,
    ok: actual !== null && actual === expected,
  };
}

function install() {
  const python = process.platform === "win32" ? "python" : "python3";
  const version = spawnSync(python, ["--version"], { encoding: "utf8" });
  const match = /Python (\d+)\.(\d+)/.exec(
    `${version.stdout}${version.stderr}`,
  );
  if (
    !match ||
    Number(match[1]) < 3 ||
    (Number(match[1]) === 3 && Number(match[2]) < 11)
  ) {
    throw new Error(
      "Python 3.11+ is required on PATH to install the GDScript tools.",
    );
  }
  const steps = [
    [python, ["-m", "venv", VENV]],
    [
      join(BIN, `python${EXE}`),
      [
        "-m",
        "pip",
        "install",
        "--disable-pip-version-check",
        "--require-virtualenv",
        "--require-hashes",
        "-r",
        REQUIREMENTS,
      ],
    ],
  ];
  for (const [command, args] of steps) {
    const result = spawnSync(command, args, { stdio: "inherit" });
    if (result.status !== 0)
      throw new Error(`${command} ${args.join(" ")} failed`);
  }
  console.log(`Python tools installed in ${VENV}.`);
}

if (
  process.argv[1] &&
  resolve(process.argv[1]) === fileURLToPath(import.meta.url)
) {
  const command = process.argv[2];
  try {
    if (command !== "install")
      throw new Error(`Unknown command: ${command ?? "(none)"}; use install`);
    install();
  } catch (error) {
    console.error(error instanceof Error ? error.message : error);
    process.exit(1);
  }
}
