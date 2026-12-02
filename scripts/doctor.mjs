#!/usr/bin/env node

/**
 * `pnpm doctor [--quick]`: report whether this machine has the pinned toolchain.
 * Resolves and reports only; never downloads or installs (ENG-TOOLCHAIN-001).
 * `--quick` skips the probes that start a compiler environment and is what the
 * agent session-start hook runs.
 *
 * @see ../docs/reference/tooling.md
 * @see ../spec/invariants.md#eng-toolchain-001
 */

import { spawnSync } from "node:child_process";
import { existsSync, readFileSync } from "node:fs";
import { join } from "node:path";
import {
  clangFormat,
  resolveNativeToolchain,
  resolveWasmToolchain,
} from "../core/scripts/toolchain.mjs";
import { mainIfInvoked } from "./agent-hooks/io.mjs";
import { actionlint } from "./ci-check.mjs";
import {
  assertGodotVersion,
  assertWebExportTemplates,
  resolvePnpm,
} from "./godot-bin.mjs";
import { toolStatus } from "./python-tools.mjs";
import { ROOT } from "./reports.mjs";

/** The Node major pinned in `.nvmrc`. */
export function pinnedNodeMajor(root = ROOT) {
  return Number(readFileSync(join(root, ".nvmrc"), "utf8").trim());
}

/** The pnpm version pinned by `packageManager` in the root package.json. */
export function pinnedPnpm(root = ROOT) {
  const pkg = JSON.parse(readFileSync(join(root, "package.json"), "utf8"));
  return String(pkg.packageManager ?? "").replace(/^pnpm@/, "");
}

function expectEqual(name, expected, actual) {
  if (actual !== expected) {
    throw new Error(`${name}: expected ${expected}, got ${actual}`);
  }
  return String(actual);
}

function pythonProbe(name) {
  const status = toolStatus(name);
  if (!status.ok) {
    throw new Error(
      `${name}: expected ${status.expected}, got ${status.actual ?? "not installed"}; run \`pnpm tools:python\``,
    );
  }
  return status.actual;
}

/** `[name, quick, probe]`; a probe returns a detail string or throws. */
export function defaultProbes(root = ROOT) {
  return [
    [
      "Node",
      true,
      () =>
        expectEqual(
          "Node major",
          pinnedNodeMajor(root),
          Number(process.versions.node.split(".")[0]),
        ),
    ],
    [
      "pnpm",
      true,
      () => {
        const pnpm = resolvePnpm();
        const result = spawnSync(pnpm.command, [...pnpm.prefix, "--version"], {
          encoding: "utf8",
        });
        return expectEqual(
          "pnpm",
          pinnedPnpm(root),
          String(result.stdout).trim(),
        );
      },
    ],
    ["Godot", true, () => assertGodotVersion().normalized],
    ["clang-format", true, () => clangFormat()],
    ["gdformat", true, () => pythonProbe("gdformat")],
    ["gdlint", true, () => pythonProbe("gdlint")],
    ["gd-tools", true, () => pythonProbe("gd-tools")],
    [
      "godot-cpp checkout",
      true,
      () => {
        const dir = join(root, "game", "native", "godot-cpp");
        if (!existsSync(join(dir, "CMakeLists.txt"))) {
          throw new Error(
            `${dir} is missing; run \`pnpm --filter @pugo/game native:fetch\``,
          );
        }
        return dir;
      },
    ],
    ["actionlint", true, () => actionlint()],
    ["C++ toolchain", false, () => resolveNativeToolchain().clang],
    ["MSVC toolset", false, () => resolveNativeToolchain().msvc],
    [
      "Emscripten",
      false,
      () => resolveWasmToolchain(resolveNativeToolchain()).emcc ?? "ok",
    ],
    ["Web export templates", false, () => assertWebExportTemplates().dir],
  ];
}

/** Runs the selected probes; `{ ok, lines, results }`. */
export function runDoctor({ quick, probes }) {
  const results = [];
  for (const [name, isQuick, probe] of probes) {
    if (quick && !isQuick) continue;
    try {
      results.push({ name, ok: true, detail: String(probe()) });
    } catch (error) {
      results.push({ name, ok: false, detail: String(error.message ?? error) });
    }
  }
  const failed = results.filter((result) => !result.ok).length;
  const lines = results.map(
    (result) =>
      `${result.ok ? "PASS" : "FAIL"}  ${result.name}: ${result.detail}`,
  );
  lines.push(
    `PUGO_RESULT ${JSON.stringify({
      kind: "doctor",
      mode: quick ? "quick" : "full",
      probes: results.length,
      failed,
      passed: failed === 0 ? 1 : 0,
    })}`,
  );
  return { ok: failed === 0, lines, results };
}

export function doctorMain(argv, deps = { probes: defaultProbes() }) {
  const report = runDoctor({
    quick: argv.includes("--quick"),
    probes: deps.probes,
  });
  return { output: report.lines.join("\n"), exitCode: report.ok ? 0 : 1 };
}

if (mainIfInvokedCli()) {
  const { output, exitCode } = doctorMain(process.argv.slice(2));
  console.log(output);
  process.exitCode = exitCode;
}

function mainIfInvokedCli() {
  return mainIfInvoked.isEntry?.(import.meta.url) ?? isEntry(import.meta.url);
}

function isEntry(moduleUrl) {
  return (
    Boolean(process.argv[1]) &&
    new URL(`file:///${process.argv[1].replaceAll("\\", "/")}`).href
      .toLowerCase()
      .replace("file:////", "file:///") === moduleUrl.toLowerCase()
  );
}
