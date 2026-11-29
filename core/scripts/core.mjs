#!/usr/bin/env node

/**
 * @pugo/core task runner.
 *
 *   toolchain               resolve and print the pinned toolchain (fails closed)
 *   lint                    CORE-001 policy scan, then clang-tidy (warnings are errors)
 *   format | format:check   clang-format over src/, include/, tests/
 *   typecheck               configure + compile the native preset
 *   test                    native and Wasm suites + DET-001 digest parity
 *   test:coverage           clang source-based coverage, 100% per file
 *   check                   toolchain → lint → format:check → typecheck → tooling
 *
 * @see ../../docs/reference/core.md
 * @see ../../docs/reference/tooling.md
 */

import { spawnSync } from "node:child_process";
import {
  existsSync,
  mkdirSync,
  readdirSync,
  rmSync,
  writeFileSync,
} from "node:fs";
import { join, relative, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { evaluateCoverage } from "./coverage-gate.mjs";
import {
  clangFormat,
  resolveNativeToolchain,
  resolveWasmToolchain,
} from "./toolchain.mjs";

const CORE_ROOT = resolve(fileURLToPath(new URL(".", import.meta.url)), "..");
const REPO_ROOT = resolve(CORE_ROOT, "..");
const COMMAND = process.argv[2];
const EXE = process.platform === "win32" ? ".exe" : "";

function run(
  command,
  args,
  { env = process.env, cwd = CORE_ROOT, capture = false, shell = false } = {},
) {
  const result = spawnSync(command, args, {
    cwd,
    env,
    encoding: "utf8",
    shell,
    maxBuffer: 64 * 1024 * 1024,
  });
  if (!capture) {
    process.stdout.write(result.stdout ?? "");
    process.stderr.write(result.stderr ?? "");
  }
  if (result.error) throw result.error;
  return result;
}

function must(result, what) {
  if (result.status !== 0) {
    if (result.stdout) process.stdout.write(result.stdout);
    if (result.stderr) process.stderr.write(result.stderr);
    throw new Error(`${what} failed (exit ${result.status})`);
  }
  return result;
}

function build(preset, env) {
  must(
    run("cmake", ["--preset", preset, "--log-level=WARNING"], { env }),
    `cmake configure (${preset})`,
  );
  must(
    run("cmake", ["--build", "--preset", preset], { env }),
    `cmake build (${preset})`,
  );
}

function sources(dirs, pattern) {
  const found = [];
  const walk = (dir) => {
    if (!existsSync(dir)) return;
    for (const entry of readdirSync(dir, { withFileTypes: true })) {
      const full = join(dir, entry.name);
      if (entry.isDirectory()) walk(full);
      else if (pattern.test(entry.name)) found.push(full);
    }
  };
  for (const dir of dirs) walk(join(CORE_ROOT, dir));
  return found.sort();
}

const FORMATTED = () => sources(["src", "include", "tests"], /\.(cpp|hpp)$/);

function format(check) {
  const files = FORMATTED();
  const args = check ? ["--dry-run", "--Werror", ...files] : ["-i", ...files];
  must(run(clangFormat(), args), check ? "clang-format check" : "clang-format");
  console.log(
    `clang-format ${check ? "check passed" : "applied"} (${files.length} files).`,
  );
}

function digestLines(text) {
  return text
    .split(/\r?\n/)
    .filter((line) => line.startsWith("DIGEST "))
    .join("\n");
}

function suitePassed(result, label) {
  if (
    result.status !== 0 ||
    !/PUGO_RESULT \{.*"status":"PASS"/.test(result.stdout ?? "")
  ) {
    throw new Error(`${label} core suites failed (exit ${result.status})`);
  }
}

function test() {
  const native = resolveNativeToolchain();
  build("native", native.env);
  const nativeRun = run(
    join(CORE_ROOT, "build", "native", `pugo_core_tests${EXE}`),
    [],
    { env: native.env },
  );
  suitePassed(nativeRun, "native");

  const wasm = resolveWasmToolchain(native);
  build("wasm", wasm.env);
  // Emscripten emits CommonJS; this package is ESM, so scope the build folder.
  writeFileSync(
    join(CORE_ROOT, "build", "wasm", "package.json"),
    '{ "type": "commonjs" }\n',
  );
  const wasmRun = run(
    process.execPath,
    [join(CORE_ROOT, "build", "wasm", "pugo_core_tests.js")],
    {
      env: wasm.env,
    },
  );
  suitePassed(wasmRun, "wasm");

  const nativeDigests = digestLines(nativeRun.stdout);
  const wasmDigests = digestLines(wasmRun.stdout);
  const fixtures = nativeDigests ? nativeDigests.split("\n").length : 0;
  const parity = fixtures > 0 && nativeDigests === wasmDigests;
  console.log(
    `PUGO_RESULT ${JSON.stringify({
      kind: "core-parity",
      status: parity ? "PASS" : "FAIL",
      fixtures,
      native: native.clang,
      emscripten: wasm.emscripten,
      failed: parity ? 0 : 1,
      passed: parity ? 1 : 0,
    })}`,
  );
  if (!parity) {
    throw new Error(
      `DET-001 native/Wasm digest mismatch:\n--- native\n${nativeDigests}\n--- wasm\n${wasmDigests}`,
    );
  }
}

function testCoverage() {
  const native = resolveNativeToolchain();
  const buildDir = join(CORE_ROOT, "build", "coverage");
  const profiles = join(buildDir, "profiles");
  rmSync(profiles, { recursive: true, force: true });
  mkdirSync(profiles, { recursive: true });
  build("coverage", native.env);
  const exe = join(buildDir, `pugo_core_tests${EXE}`);
  const result = run(exe, [], {
    env: {
      ...native.env,
      LLVM_PROFILE_FILE: join(profiles, "pugo-%p.profraw"),
    },
    capture: true,
  });
  suitePassed(result, "coverage");
  const raw = readdirSync(profiles).filter((name) => name.endsWith(".profraw"));
  if (raw.length === 0)
    throw new Error("coverage run produced no .profraw profile");
  const merged = join(buildDir, "pugo.profdata");
  must(
    run(native.profdata, [
      "merge",
      "-sparse",
      ...raw.map((name) => join(profiles, name)),
      "-o",
      merged,
    ]),
    "llvm-profdata merge",
  );
  const exported = must(
    run(
      native.cov,
      ["export", "-summary-only", `-instr-profile=${merged}`, exe],
      { capture: true },
    ),
    "llvm-cov export",
  );
  const report = JSON.parse(exported.stdout);
  const outDir = join(CORE_ROOT, "coverage");
  mkdirSync(outDir, { recursive: true });
  writeFileSync(join(outDir, "coverage-summary.json"), exported.stdout);
  const inventory = sources(["src"], /\.cpp$/).map((full) =>
    relative(REPO_ROOT, full).replaceAll("\\", "/"),
  );
  must(
    run(native.cov, [
      "report",
      `-instr-profile=${merged}`,
      exe,
      "-show-branch-summary",
      ...sources(["src", "include"], /\.(cpp|hpp)$/),
    ]),
    "llvm-cov report",
  );
  const verdict = evaluateCoverage(report, inventory, REPO_ROOT);
  console.log(
    `PUGO_RESULT ${JSON.stringify({
      kind: "core-coverage",
      status: verdict.ok ? "PASS" : "FAIL",
      files: verdict.checked.length,
      inventory: inventory.length,
      failed: verdict.problems.length,
      passed: verdict.ok ? 1 : 0,
    })}`,
  );
  if (!verdict.ok) {
    throw new Error(
      `COVERAGE-001 core gate failed:\n  - ${verdict.problems.join("\n  - ")}`,
    );
  }
  console.log(
    `COVERAGE-001 core: ${verdict.checked.length} product file(s) at 100% lines, functions, regions, branches.`,
  );
}

function toolchain() {
  const native = resolveNativeToolchain();
  const wasm = resolveWasmToolchain(native);
  console.log(
    `PUGO_RESULT ${JSON.stringify({
      kind: "core-toolchain",
      status: "PASS",
      clang: native.clang,
      emscripten: wasm.emscripten,
      failed: 0,
      passed: 1,
    })}`,
  );
}

function runNodeScript(script) {
  must(run(process.execPath, [join(CORE_ROOT, "scripts", script)]), script);
}

function tidy() {
  const native = resolveNativeToolchain();
  // The native configure writes compile_commands.json, which clang-tidy reads.
  must(
    run("cmake", ["--preset", "native", "--log-level=WARNING"], {
      env: native.env,
    }),
    "cmake configure (native)",
  );
  const files = sources(["src", "tests"], /\.cpp$/);
  must(
    run(
      native.tidy,
      ["-p", join(CORE_ROOT, "build", "native"), "--quiet", ...files],
      { env: native.env },
    ),
    "clang-tidy",
  );
  console.log(`clang-tidy passed (${files.length} translation units).`);
}

function lint() {
  runNodeScript("lint.mjs");
  tidy();
}

function check() {
  toolchain();
  lint();
  format(true);
  build("native", resolveNativeToolchain().env);
  runNodeScript("test-coverage-gate.mjs");
}

const commands = {
  toolchain,
  lint,
  tidy,
  format: () => format(false),
  "format:check": () => format(true),
  typecheck: () => build("native", resolveNativeToolchain().env),
  test,
  "test:coverage": testCoverage,
  check,
};

if (!commands[COMMAND]) {
  console.error(`Unknown core command: ${COMMAND}`);
  process.exit(1);
}

try {
  commands[COMMAND]();
} catch (error) {
  console.error(error instanceof Error ? error.message : error);
  process.exit(1);
}
