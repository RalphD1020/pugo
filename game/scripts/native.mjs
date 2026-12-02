#!/usr/bin/env node

/**
 * @pugo/game native bridge task runner (W01).
 *
 *   fetch                    clone godot-cpp at the pinned tag, verify the commit
 *   build [preset...]        configure + build bridge presets (default: windows-debug)
 *   format | format:check    clang-format the bridge sources (root .clang-format)
 *   tidy                     clang-tidy the bridge (game/native/src/.clang-tidy)
 *
 * The bridge library lands in game/bin/ where game/pugo_native.gdextension
 * resolves it. Toolchain resolution and version pins are the core's
 * (core/scripts/toolchain.mjs).
 *
 * @see ../../docs/reference/godot.md
 * @see ../native/CMakeLists.txt
 */

import { spawnSync } from "node:child_process";
import {
  copyFileSync,
  existsSync,
  mkdirSync,
  readdirSync,
  readFileSync,
  rmSync,
  writeFileSync,
} from "node:fs";
import { join, relative, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { evaluateCoverage } from "../../core/scripts/coverage-gate.mjs";
import {
  clangFormat,
  resolveNativeToolchain,
  resolveWasmToolchain,
} from "../../core/scripts/toolchain.mjs";
import {
  HARNESS_FIXED_FPS,
  parsePugoResult,
  resolveGodot,
} from "../../scripts/godot-bin.mjs";

export const GODOT_CPP_TAG = "godot-4.5-stable";
export const GODOT_CPP_COMMIT = "e83fd0904c13356ed1d4c3d09f8bb9132bdc6b77";
const GAME_ROOT = resolve(fileURLToPath(new URL(".", import.meta.url)), "..");
const NATIVE = join(GAME_ROOT, "native");
const GODOT_CPP = join(NATIVE, "godot-cpp");
const REPO_ROOT = resolve(GAME_ROOT, "..");
// Bridge headers hold declarations and the godot-cpp GDCLASS expansion
// (third-party generated code); `coverage()` fails if one ever gains a
// first-party function body, which would then need gating.
const BRIDGE = /^game\/native\/src\/[^/]+\.cpp$/;
const FUNCTION_BODY = /\)\s*(const\s*)?(noexcept\s*)?(override\s*)?\{/;

function run(
  command,
  args,
  { env = process.env, cwd = NATIVE, capture = false } = {},
) {
  const result = spawnSync(command, args, {
    cwd,
    env,
    encoding: "utf8",
    stdio: capture ? "pipe" : "inherit",
    maxBuffer: 64 * 1024 * 1024,
  });
  if (result.error) throw result.error;
  return result;
}

function must(result, what) {
  if (result.status !== 0)
    throw new Error(`${what} failed (exit ${result.status})`);
  return result;
}

export function pinnedCommit() {
  if (!existsSync(join(GODOT_CPP, ".git"))) return null;
  return run("git", ["-C", GODOT_CPP, "rev-parse", "HEAD"], {
    capture: true,
  }).stdout.trim();
}

function fetch() {
  if (!existsSync(GODOT_CPP)) {
    must(
      run("git", [
        "clone",
        "--depth",
        "1",
        "--branch",
        GODOT_CPP_TAG,
        "https://github.com/godotengine/godot-cpp",
        GODOT_CPP,
      ]),
      "git clone godot-cpp",
    );
  }
  const commit = pinnedCommit();
  if (commit !== GODOT_CPP_COMMIT) {
    throw new Error(
      `godot-cpp at ${commit ?? "(missing)"}; expected ${GODOT_CPP_TAG} ${GODOT_CPP_COMMIT}. ` +
        "Delete game/native/godot-cpp and re-run `node game/scripts/native.mjs fetch`.",
    );
  }
  console.log(
    `godot-cpp ${GODOT_CPP_TAG} (${GODOT_CPP_COMMIT.slice(0, 12)}) ready.`,
  );
}

export function build(presets) {
  fetch();
  const native = resolveNativeToolchain();
  for (const preset of presets) {
    const env = preset.startsWith("web")
      ? resolveWasmToolchain(native).env
      : native.env;
    must(
      run("cmake", ["--preset", preset, "--log-level=WARNING"], { env }),
      `configure ${preset}`,
    );
    must(
      run("cmake", ["--build", "--preset", preset], { env }),
      `build ${preset}`,
    );
  }
}

function bridgeSources(pattern) {
  const dir = join(NATIVE, "src");
  return readdirSync(dir)
    .filter((name) => pattern.test(name))
    .sort()
    .map((name) => join(dir, name));
}

function format(check) {
  const files = bridgeSources(/\.(cpp|hpp)$/);
  if (files.length === 0)
    throw new Error("no bridge sources under game/native/src");
  const args = check ? ["--dry-run", "--Werror", ...files] : ["-i", ...files];
  must(run(clangFormat(), args), check ? "clang-format check" : "clang-format");
  console.log(
    `bridge clang-format ${check ? "check passed" : "applied"} (${files.length} files).`,
  );
}

function tidy() {
  build(["windows-debug"]);
  const native = resolveNativeToolchain();
  const files = bridgeSources(/\.cpp$/);
  must(
    run(
      native.tidy,
      ["-p", join(NATIVE, "build", "windows-debug"), "--quiet", ...files],
      { env: native.env },
    ),
    "bridge clang-tidy",
  );
  console.log(`bridge clang-tidy passed (${files.length} translation units).`);
}

/**
 * COVERAGE-001 for the bridge: build the instrumented `windows-coverage`
 * library, run the real Godot suites against it, and gate every
 * `game/native/src` file at 100% lines, functions, regions and branches with
 * the core's gate. The debug library is rebuilt afterwards either way, since
 * both presets write the same file Godot loads.
 */
function coverage() {
  const bodies = bridgeSources(/\.hpp$/).filter((file) =>
    FUNCTION_BODY.test(readFileSync(file, "utf8")),
  );
  if (bodies.length > 0) {
    throw new Error(
      `bridge headers define functions; gate them: ${bodies.join(", ")}`,
    );
  }
  const native = resolveNativeToolchain();
  const out = join(REPO_ROOT, ".reports", "native-coverage");
  const profiles = join(out, "profiles");
  rmSync(out, { recursive: true, force: true });
  mkdirSync(profiles, { recursive: true });
  // Both presets write the same library; removing it makes each build relink
  // instead of trusting the other preset's output as up to date.
  const loaded = () =>
    readdirSync(join(GAME_ROOT, "bin"))
      .filter((name) =>
        /^pugo_native\.windows\.template_debug.*\.dll$/.test(name),
      )
      .forEach((name) => rmSync(join(GAME_ROOT, "bin", name), { force: true }));
  loaded();
  build(["windows-coverage"]);
  try {
    const godot = resolveGodot();
    const suites = run(
      godot.binary,
      [
        "--headless",
        "--fixed-fps",
        String(HARNESS_FIXED_FPS),
        "--path",
        GAME_ROOT,
        "res://tests/harness/run_headless.tscn",
      ],
      {
        cwd: GAME_ROOT,
        env: {
          ...process.env,
          LLVM_PROFILE_FILE: join(profiles, "bridge-%p.profraw"),
        },
        capture: true,
      },
    );
    const pugo = parsePugoResult(`${suites.stdout}${suites.stderr}`);
    if (suites.status !== 0 || pugo?.status !== "PASS") {
      process.stdout.write(suites.stdout ?? "");
      throw new Error("Godot suites failed under the instrumented bridge");
    }
    const raw = readdirSync(profiles).map((name) => join(profiles, name));
    if (raw.length === 0)
      throw new Error("bridge coverage produced no profile");
    const merged = join(out, "bridge.profdata");
    must(
      run(native.profdata, ["merge", "-sparse", ...raw, "-o", merged]),
      "llvm-profdata merge",
    );
    // Kept beside the report: the debug rebuild below replaces the library
    // Godot loads, and `llvm-cov show` needs the instrumented one.
    const library = join(out, "pugo_native.instrumented.dll");
    copyFileSync(
      readdirSync(join(GAME_ROOT, "bin"))
        .filter((name) =>
          /^pugo_native\.windows\.template_debug.*\.dll$/.test(name),
        )
        .map((name) => join(GAME_ROOT, "bin", name))[0],
      library,
    );
    const exported = must(
      run(
        native.cov,
        ["export", "-summary-only", `-instr-profile=${merged}`, library],
        {
          capture: true,
        },
      ),
      "llvm-cov export",
    );
    writeFileSync(join(out, "coverage-summary.json"), exported.stdout);
    const sources = bridgeSources(/\.(cpp|hpp)$/);
    must(
      run(native.cov, [
        "report",
        `-instr-profile=${merged}`,
        library,
        "-show-branch-summary",
        ...sources,
      ]),
      "llvm-cov report",
    );
    const inventory = bridgeSources(/\.cpp$/).map((file) =>
      relative(REPO_ROOT, file).replaceAll("\\", "/"),
    );
    const verdict = evaluateCoverage(
      JSON.parse(exported.stdout),
      inventory,
      REPO_ROOT,
      BRIDGE,
    );
    console.log(
      `PUGO_RESULT ${JSON.stringify({
        kind: "bridge-coverage",
        status: verdict.ok ? "PASS" : "FAIL",
        files: verdict.checked.length,
        inventory: inventory.length,
        failed: verdict.problems.length,
        passed: verdict.ok ? 1 : 0,
      })}`,
    );
    if (!verdict.ok) {
      throw new Error(
        `COVERAGE-001 bridge gate failed:\n  - ${verdict.problems.join("\n  - ")}`,
      );
    }
  } finally {
    loaded();
    build(["windows-debug"]);
  }
}

const [command, ...rest] = process.argv.slice(2);
const commands = {
  fetch,
  coverage,
  build: () => build(rest.length > 0 ? rest : ["windows-debug"]),
  format: () => format(false),
  "format:check": () => format(true),
  tidy,
};

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  if (!commands[command]) {
    console.error(`Unknown native command: ${command}`);
    process.exit(1);
  }
  try {
    commands[command]();
  } catch (error) {
    console.error(error instanceof Error ? error.message : error);
    process.exit(1);
  }
}
