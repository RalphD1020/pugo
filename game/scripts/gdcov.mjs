#!/usr/bin/env node

/**
 * Measured GDScript coverage on the gdcov runner (COVERAGE-001).
 *
 *   node game/scripts/gdcov.mjs install  `pnpm tools:gdcov`: the pinned gdcov
 *                                        runner and gdUnit4 Coverage extension,
 *                                        digest-verified, into .tools/gdcov
 *   node game/scripts/gdcov.mjs run      `pnpm --filter @pugo/game coverage:gdscript`
 *
 * gdcov is a patched Godot 4.7 build used only to measure; behavior is gated
 * on the pinned 4.7.2 by `pnpm test`, and the extension never enters game/.
 * A run copies the project to .reports/gdscript-coverage/project, adds the
 * extension, imports with the pinned Godot, qualifies the collector against
 * CoverageCalibration, then runs every suite once per shard of at most 20
 * source files (the trial's silent per-session limit) and evaluates each file
 * from the raw LCOV records. Exit 1 unless the collector qualified, every
 * suite passed under gdcov and every file is 100%. Only `install` downloads.
 *
 * @see ../../scripts/gdscript-coverage.mjs
 * @see ../../docs/reference/testing.md
 */

import { createHash } from "node:crypto";
import { spawnSync } from "node:child_process";
import {
  cpSync,
  existsSync,
  mkdirSync,
  readdirSync,
  readFileSync,
  rmSync,
  writeFileSync,
} from "node:fs";
import { basename, dirname, join, relative, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import {
  HARNESS_FIXED_FPS,
  parseEngineIssues,
  parsePugoResult,
  resolveGodot,
} from "../../scripts/godot-bin.mjs";
import {
  CALIBRATION,
  calibrationIssues,
  evaluate,
  hasExecutableCode,
  parseLcov,
  shard,
} from "../../scripts/gdscript-coverage.mjs";
import { writeReport } from "../../scripts/reports.mjs";
import { PINS } from "../../scripts/toolchain-pins.mjs";

const GAME = resolve(dirname(fileURLToPath(import.meta.url)), "..");
const ROOT = resolve(GAME, "..");
const TOOLS = join(ROOT, ".tools", "gdcov");
const OUT = join(ROOT, ".reports", "gdscript-coverage");
const PROJECT = join(OUT, "project");
const RELEASES =
  "https://github.com/godot-gdunit-labs/gdUnit4-coverage/releases/download";
const RUNNER_VERSION = PINS.gdcov.runnerVersion;
const RUNNER = {
  win32: {
    url: `${RELEASES}/gdcov-4.7-stable/gdcov-4.7-stable-windows-x86_64.zip`,
    sha256: PINS.gdcov.windowsRunnerZipSha256,
    binary: "gdcov-4.7-stable.exe",
  },
  linux: {
    url: `${RELEASES}/gdcov-4.7-stable/gdcov-4.7-stable-linux-x86_64.zip`,
    sha256: PINS.gdcov.linuxRunnerZipSha256,
    binary: "gdcov-4.7-stable.x86_64",
  },
};
const EXTENSION = {
  url: `${RELEASES}/v${PINS.gdcov.extensionVersion}/gdUnit4-coverage-${PINS.gdcov.extensionVersion}-trial.zip`,
  sha256: PINS.gdcov.extensionZipSha256,
};
// `.godot` is never copied: the 4.7.2 editor exits with an access violation
// when a scan registers a new extension into an existing import cache, and a
// fresh import does not. The copy is imported from scratch and must exit 0.
const COPY_EXCLUDE = new Set([
  ".godot",
  "native",
  ".turbo",
  "coverage",
  "node_modules",
]);
const RUN_TIMEOUT_MS = 20 * 60_000;

function runnerAsset() {
  const asset = RUNNER[process.platform];
  if (!asset) throw new Error(`gdcov is not pinned for ${process.platform}`);
  return asset;
}

async function download({ url, sha256 }, into) {
  const response = await fetch(url);
  if (!response.ok) throw new Error(`${url}: HTTP ${response.status}`);
  const bytes = Buffer.from(await response.arrayBuffer());
  const actual = createHash("sha256").update(bytes).digest("hex");
  if (actual !== sha256) {
    throw new Error(`${basename(url)} digest mismatch: got ${actual}`);
  }
  mkdirSync(into, { recursive: true });
  const archive = join(into, basename(url));
  writeFileSync(archive, bytes);
  const [command, args] =
    process.platform === "win32"
      ? ["tar", ["-xf", archive, "-C", into]]
      : ["unzip", ["-q", "-o", archive, "-d", into]];
  const extract = spawnSync(command, args, { stdio: "inherit" });
  rmSync(archive);
  if (extract.status !== 0) throw new Error(`could not extract ${archive}`);
}

async function install() {
  rmSync(TOOLS, { recursive: true, force: true });
  await download(runnerAsset(), join(TOOLS, "runner"));
  await download(EXTENSION, join(TOOLS, "extension"));
  console.log(
    `gdcov ${RUNNER_VERSION} and gdUnit4 Coverage 0.1.4 in ${TOOLS}.`,
  );
}

/** The installed runner after a version check; throws when absent. */
export function gdcovRunner() {
  const binary = join(TOOLS, "runner", runnerAsset().binary);
  const addon = join(TOOLS, "extension", "addons", "gdunit4_coverage");
  if (!existsSync(binary) || !existsSync(addon)) {
    throw new Error("gdcov is not installed. Run `pnpm tools:gdcov`.");
  }
  const version = spawnSync(binary, ["--headless", "--version"], {
    encoding: "utf8",
  });
  const actual = String(version.stdout ?? "")
    .trim()
    .split(/\r?\n/)
    .at(-1);
  if (actual !== RUNNER_VERSION) {
    throw new Error(`gdcov ${actual} found, ${RUNNER_VERSION} pinned`);
  }
  return { binary, addon };
}

function sourceInventory() {
  return readdirSync(join(GAME, "src"), { recursive: true })
    .map((entry) => String(entry).replaceAll("\\", "/"))
    .filter((entry) => entry.endsWith(".gd"))
    .map((entry) => `res://src/${entry}`)
    .sort();
}

function prepareProject(addon) {
  rmSync(PROJECT, { recursive: true, force: true });
  mkdirSync(PROJECT, { recursive: true });
  for (const entry of readdirSync(GAME)) {
    if (COPY_EXCLUDE.has(entry)) continue;
    cpSync(join(GAME, entry), join(PROJECT, entry), { recursive: true });
  }
  cpSync(addon, join(PROJECT, "addons", "gdunit4_coverage"), {
    recursive: true,
  });
  const imported = spawnSync(
    resolveGodot().binary,
    ["--headless", "--path", PROJECT, "--import"],
    { encoding: "utf8", timeout: RUN_TIMEOUT_MS },
  );
  if (imported.status !== 0) {
    throw new Error(`import failed:\n${imported.stdout}${imported.stderr}`);
  }
  return readFileSync(join(PROJECT, "project.godot"), "utf8");
}

function session(runner, baseSettings, name, files, options = {}) {
  const { countHits = false, env = {} } = options;
  const lcov = join(OUT, `${name}.lcov`).replaceAll("\\", "/");
  rmSync(lcov, { force: true });
  const include = files.map((file) => `"${file}"`).join(", ");
  writeFileSync(
    join(PROJECT, "project.godot"),
    `${baseSettings}\n[gdunit4_coverage]\n\nfilter/include_paths=PackedStringArray(${include})\nexport/lcov_path="${lcov}"\nrunner/count_hits=${countHits}\n`,
  );
  const result = spawnSync(
    runner.binary,
    [
      "--headless",
      "-d",
      "--fixed-fps",
      String(HARNESS_FIXED_FPS),
      "--path",
      PROJECT,
      "res://tests/harness/run_headless.tscn",
    ],
    {
      encoding: "utf8",
      env: { ...process.env, PUGO_COVERAGE_LCOV: lcov, ...env },
      input: "q\n".repeat(8),
      maxBuffer: 256 * 1024 * 1024,
      timeout: RUN_TIMEOUT_MS,
    },
  );
  const text = `${result.stdout ?? ""}${result.stderr ?? ""}`;
  writeFileSync(join(OUT, `${name}.log`), text);
  const issues = parseEngineIssues(text);
  return {
    name,
    status: result.status,
    pugo: parsePugoResult(text),
    engineProblems: [...issues.errors, ...issues.warnings],
    records: existsSync(lcov)
      ? parseLcov(readFileSync(lcov, "utf8"), PROJECT)
      : new Map(),
  };
}

/** Calibrates both recording modes; returns each verdict and the mode to use. */
function calibrate(runner, base) {
  const modes = [false, true].map((countHits) => {
    const run = session(
      runner,
      base,
      `calibration-count-hits-${countHits}`,
      [CALIBRATION.file],
      {
        countHits,
        env: { PUGO_COVERAGE_MODE: "calibration" },
      },
    );
    const issues =
      run.status === 0 && run.engineProblems.length === 0
        ? calibrationIssues(run.records)
        : {
            collector: [`calibration session failed (exit ${run.status})`],
            branches: [],
          };
    return { countHits, ...issues };
  });
  const usable = modes.filter((mode) => mode.collector.length === 0);
  const chosen =
    usable.find((mode) => mode.branches.length === 0) ?? usable[0] ?? null;
  return { modes, chosen };
}

function prepare() {
  const runner = gdcovRunner();
  const native = spawnSync(
    process.execPath,
    [join(GAME, "scripts", "native.mjs"), "build"],
    {
      stdio: "inherit",
    },
  );
  if (native.status !== 0) throw new Error("native bridge build failed");
  mkdirSync(OUT, { recursive: true });
  return { runner, base: prepareProject(runner.addon) };
}

const percent = ({ found, hit }) =>
  found === 0
    ? "n/a"
    : `${((100 * hit) / found).toFixed(1)}% (${hit}/${found})`;

function calibrationLines(calibration) {
  return calibration.modes.flatMap((mode) => [
    `Calibration (count_hits=${mode.countHits}): collector ${mode.collector.length === 0 ? "valid" : "INVALID"}, branches ${mode.branches.length === 0 ? "reliable" : "UNRELIABLE"}`,
    ...[...mode.collector, ...mode.branches].map((issue) => `- ${issue}`),
  ]);
}

function markdown(report) {
  const coverage = report.coverage;
  return [
    "# Pugo GDScript coverage (diagnostic)",
    "",
    `RESULT: ${report.result}`,
    `Qualification: ${report.qualification}`,
    "",
    `Collector: gdcov ${RUNNER_VERSION} + gdUnit4 Coverage ${PINS.gdcov.extensionVersion} (provisional, trial; ${report.shards} shard(s); count_hits=${report.countHits})`,
    ...calibrationLines(report.calibration),
    `Suites under gdcov: ${report.suitesOk ? "passed" : "FAILED"}`,
    ...report.sessionProblems.map((problem) => `- ${problem}`),
    "",
    `Scripts: ${coverage.files} (measured ${coverage.measured}, no executable code ${coverage.noExecutableCode}, unmeasured ${coverage.unmeasured}, invalid ${coverage.invalid}); at 100%: ${coverage.passing}`,
    `Lines: ${percent(coverage.lineTotals)}`,
    `Functions: ${percent(coverage.functionTotals)}`,
    `Branch arms: ${percent(coverage.branchTotals)} (${coverage.branches})`,
    "",
    "| File | Status | Lines | Functions | Branch arms | Missed |",
    "| --- | --- | --- | --- | --- | --- |",
    ...coverage.rows.map((row) =>
      row.status === "measured"
        ? `| ${row.file} | measured | ${percent(row.lines)} | ${percent(row.functions)} | ${percent(row.branches)} | ${row.missed.slice(0, 8).join(", ")}${row.missed.length > 8 ? ", …" : ""} |`
        : `| ${row.file} | ${row.status} | — | — | — | ${row.missed.join(", ")} |`,
    ),
    "",
    `FINAL: ${report.result}`,
    "",
  ].join("\n");
}

function runCalibration() {
  const { runner, base } = prepare();
  const calibration = calibrate(runner, base);
  writeFileSync(join(PROJECT, "project.godot"), base);
  console.log(calibrationLines(calibration).join("\n"));
  return calibration.chosen !== null;
}

function run() {
  const { runner, base } = prepare();
  const calibration = calibrate(runner, base);
  const inventory = sourceInventory();
  const shards = calibration.chosen ? shard(inventory) : [];
  const sessions = shards.map((files, index) =>
    session(runner, base, `shard-${index + 1}`, files, {
      countHits: calibration.chosen.countHits,
    }),
  );
  writeFileSync(join(PROJECT, "project.godot"), base);
  const sessionProblems = sessions.flatMap((entry) => [
    ...(entry.status === 0 && entry.pugo?.status === "PASS"
      ? []
      : [
          `${entry.name}: suites did not pass (exit ${entry.status}, PUGO_RESULT ${entry.pugo?.status ?? "missing"})`,
        ]),
    ...entry.engineProblems.map((problem) => `${entry.name}: ${problem}`),
  ]);
  const declarationOnly = new Set(
    inventory.filter(
      (file) =>
        !hasExecutableCode(
          readFileSync(join(GAME, file.slice("res://".length)), "utf8"),
        ),
    ),
  );
  const coverage = evaluate(
    inventory,
    new Map(sessions.flatMap((entry) => [...entry.records.entries()])),
    {
      declarationOnly,
      branchesVerified: calibration.chosen?.branches.length === 0,
    },
  );
  const suitesOk = sessions.length > 0 && sessionProblems.length === 0;
  const measuredOk = calibration.chosen !== null && suitesOk && coverage.ok;
  const report = {
    result:
      calibration.chosen === null ? "BLOCKED" : measuredOk ? "PASS" : "FAIL",
    qualification:
      "blocked: gdcov is a provisional diagnostic collector (COVERAGE-001)",
    generatedAt: new Date().toISOString(),
    collector: {
      runner: RUNNER_VERSION,
      extension: PINS.gdcov.extensionVersion,
    },
    countHits: calibration.chosen?.countHits ?? null,
    shards: shards.length,
    calibration,
    suitesOk,
    sessionProblems,
    coverage,
    evidence: relative(ROOT, OUT).replaceAll("\\", "/"),
  };
  writeReport("gdscript-coverage", report, markdown(report));
  console.log(
    `PUGO_RESULT ${JSON.stringify({
      kind: "gdscript-coverage",
      status: report.result,
      qualification: "blocked",
      files: coverage.files,
      passing: coverage.passing,
      unmeasured: coverage.unmeasured,
      invalid: coverage.invalid,
      branches: coverage.branches,
      passed: 0,
    })}`,
  );
  return measuredOk;
}

if (
  process.argv[1] &&
  resolve(process.argv[1]) === fileURLToPath(import.meta.url)
) {
  const command = process.argv[2];
  try {
    if (command === "install") await install();
    else if (command === "calibrate")
      process.exitCode = runCalibration() ? 0 : 1;
    else if (command === "run") process.exitCode = run() ? 0 : 1;
    else
      throw new Error(
        `Unknown command: ${command ?? "(none)"}; use install, calibrate or run`,
      );
  } catch (error) {
    console.error(error instanceof Error ? error.message : error);
    process.exitCode = 1;
  }
}
