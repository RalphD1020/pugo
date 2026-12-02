#!/usr/bin/env node

/**
 * P4b coordinated identifier-migration pipeline (OVERHAUL-02). One repository
 * utility drives BOTH compilation environments (core `build/native`, bridge
 * `build/windows-debug`) through LLVM's own tooling — it never rewrites C++ by
 * text. A batch exports clang-tidy fixes from every applicable translation unit
 * against the current headers, then applies them once with
 * `clang-apply-replacements`, so a shared-header rename and all its references
 * (core and bridge) move together and the bridge never sees a half-renamed
 * header.
 *
 *   node scripts/tidy-migrate.mjs inventory <batch>   export + report (read-only)
 *   node scripts/tidy-migrate.mjs apply <batch>       apply the exported fixes
 *
 * `apply` mutates first-party sources; run it from a clean, recoverable git
 * state (a dedicated worktree/branch) and verify with `pnpm check` + `pnpm test`
 * before promoting. A plain `tidy` / lint never mutates.
 *
 * @see ../.impl/INDEX.md (OVERHAUL-02)
 * @see ../core/scripts/core.mjs
 * @see ../game/scripts/native.mjs
 */

import { spawnSync } from "node:child_process";
import { existsSync, mkdirSync, readdirSync, rmSync } from "node:fs";
import { join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { isEntryPoint } from "./agent-hooks/io.mjs";

const ROOT = resolve(fileURLToPath(new URL("..", import.meta.url)));
const CORE = join(ROOT, "core");
const BRIDGE = join(ROOT, "game", "native");

/**
 * Narrow per-batch naming options, applied through clang-tidy's
 * `InheritParentConfig` so the repository `.clang-tidy` stays unchanged and only
 * the batch's category is flagged. Godot-facing names are never in a batch that
 * would touch them (see `modules`).
 */
export const BATCHES = {
  "enum-constants": {
    description: "enum constants -> kName (integers unchanged)",
    options: [
      ["readability-identifier-naming.EnumConstantCase", "CamelCase"],
      ["readability-identifier-naming.EnumConstantPrefix", "k"],
    ],
  },
  constants: {
    description: "constexpr / global constants -> kName",
    options: [
      ["readability-identifier-naming.ConstexprVariableCase", "CamelCase"],
      ["readability-identifier-naming.ConstexprVariablePrefix", "k"],
      ["readability-identifier-naming.GlobalConstantCase", "CamelCase"],
      ["readability-identifier-naming.GlobalConstantPrefix", "k"],
    ],
  },
  methods: {
    description: "core functions/methods -> PascalCase (uniform)",
    // Core only: bridge methods are Godot-registered (snake_case by Godot
    // convention) and must never be renamed; bridge call sites into the core
    // are completed from compiler diagnostics after apply.
    modules: ["core"],
    options: [
      ["readability-identifier-naming.FunctionCase", "CamelCase"],
      ["readability-identifier-naming.MethodCase", "CamelCase"],
    ],
  },
  profile: {
    description: "residue of the committed core naming profile",
    // No options of its own: the inherited `core/.clang-tidy` profile decides.
    modules: ["core"],
    options: [],
  },
};

/** Source trees whose fixes are never applied (third-party, generated, build). */
export const PROTECTED_PATH_PARTS = [
  "godot-cpp",
  `${["build"].join("")}/`,
  "/build/",
  ".godot",
  "node_modules",
];

/** Whether a replacement target path is off-limits (third-party/generated). */
export function isProtectedPath(path) {
  const normalized = String(path ?? "").replaceAll("\\", "/");
  return PROTECTED_PATH_PARTS.some((part) => normalized.includes(part));
}

/**
 * `-config` value that inherits the repo profile and adds the batch options.
 * Checks are narrowed to the naming check: exported fixes from every other
 * check would be applied too, and on a half-renamed tree those are wrong
 * (definitions that look header-less get `static`, used includes get removed).
 */
export function batchConfig(batch) {
  const spec = BATCHES[batch];
  if (!spec) {
    throw new Error(
      `Unknown batch '${batch}'. Known: ${Object.keys(BATCHES).join(", ")}.`,
    );
  }
  const options = spec.options
    .map(([key, value]) => `{key: ${key}, value: ${value}}`)
    .join(", ");
  return `{InheritParentConfig: true, Checks: '-*,readability-identifier-naming', CheckOptions: [${options}]}`;
}

/**
 * Header filter spanning BOTH first-party trees (core headers + bridge src), so
 * a shared enum/type declared in `core/include` and referenced from the bridge
 * is renamed consistently no matter which module's TU encounters it. Matches
 * either path separator. `clang-apply-replacements` later dedupes the identical
 * shared-header edits the two module passes both produce.
 */
export const HEADER_FILTER =
  "(core[\\\\/](include|src|tests)|game[\\\\/]native[\\\\/]src)[\\\\/]";

/** clang-tidy argv for exporting (not applying) a module's batch fixes. */
export function exportArgs({ compileDb, config, exportFile, files }) {
  return [
    "-p",
    compileDb,
    "--quiet",
    `--header-filter=${HEADER_FILTER}`,
    `-config=${config}`,
    `-export-fixes=${exportFile}`,
    ...files,
  ];
}

/** `.cpp` translation units under a tree's listed subdirectories. */
export function translationUnits(rootDir, subdirs, listdir = readdirSync) {
  const out = [];
  const walk = (dir) => {
    for (const entry of listdir(dir, { withFileTypes: true })) {
      const full = join(dir, entry.name);
      if (entry.isDirectory()) walk(full);
      else if (entry.name.endsWith(".cpp")) out.push(full);
    }
  };
  for (const sub of subdirs) {
    const dir = join(rootDir, sub);
    if (existsSync(dir)) walk(dir);
  }
  return out;
}

/** The two modules a batch spans, with their compile DBs and TU sets. */
export function modules() {
  return [
    {
      name: "core",
      compileDb: join(CORE, "build", "native"),
      files: translationUnits(CORE, ["src", "tests"]),
    },
    {
      name: "bridge",
      compileDb: join(BRIDGE, "build", "windows-debug"),
      files: translationUnits(BRIDGE, ["src"]),
    },
  ];
}

const FIXES_DIR = join(ROOT, ".reports", "tidy-fixes");

/** Default dependencies: real toolchain + subprocess runner. */
export function defaultDeps() {
  // Imported lazily so unit tests can exercise the pure helpers without a
  // native toolchain present.
  return {
    resolveToolchain: () =>
      import("../core/scripts/toolchain.mjs").then((m) =>
        m.resolveNativeToolchain(),
      ),
    run: (command, args, env) =>
      spawnSync(command, args, { cwd: ROOT, encoding: "utf8", env }),
    fixesDir: FIXES_DIR,
  };
}

/** Export (read-only) every module's batch fixes into `fixesDir`. */
export async function inventory(batch, deps = defaultDeps()) {
  const config = batchConfig(batch);
  const native = await deps.resolveToolchain();
  rmSync(deps.fixesDir, { recursive: true, force: true });
  mkdirSync(deps.fixesDir, { recursive: true });
  const perModule = [];
  const allowed = BATCHES[batch].modules;
  const selected = modules().filter(
    (mod) => !allowed || allowed.includes(mod.name),
  );
  for (const mod of selected) {
    const exportFile = join(deps.fixesDir, `${mod.name}.yaml`);
    const result = deps.run(
      native.tidy,
      exportArgs({
        compileDb: mod.compileDb,
        config,
        exportFile,
        files: mod.files,
      }),
      native.env,
    );
    perModule.push({
      module: mod.name,
      translationUnits: mod.files.length,
      exportFile,
      exported: existsSync(exportFile),
      status: result.status,
    });
  }
  const line = `PUGO_RESULT ${JSON.stringify({
    kind: "tidy-migrate-inventory",
    batch,
    description: BATCHES[batch].description,
    modules: perModule.map(({ module, translationUnits, exported }) => ({
      module,
      translationUnits,
      exported,
    })),
  })}`;
  return { output: line, exitCode: perModule.every((m) => m.exported) ? 0 : 1 };
}

/** Apply all exported fixes once (mutating; expects a recoverable git state). */
export async function apply(batch, deps = defaultDeps()) {
  if (!BATCHES[batch]) throw new Error(`Unknown batch '${batch}'.`);
  if (!existsSync(deps.fixesDir)) {
    return {
      output: `No exported fixes in ${deps.fixesDir}; run 'inventory ${batch}' first.`,
      exitCode: 1,
    };
  }
  const native = await deps.resolveToolchain();
  const applyTool =
    native.applyReplacements ??
    native.tidy.replace(/clang-tidy(\.exe)?$/i, "clang-apply-replacements$1");
  const result = deps.run(applyTool, [deps.fixesDir], native.env);
  return {
    output: `PUGO_RESULT ${JSON.stringify({
      kind: "tidy-migrate-apply",
      batch,
      status: result.status,
    })}`,
    exitCode: result.status === 0 ? 0 : 1,
  };
}

/** Parse `<command> <batch>` argv into a dispatch. */
export function parseArgs(argv) {
  const [command, batch] = argv;
  return { command, batch };
}

export async function main(argv) {
  const { command, batch } = parseArgs(argv);
  if (command === "inventory") return inventory(batch);
  if (command === "apply") return apply(batch);
  return {
    output:
      "usage: tidy-migrate <inventory|apply> <" +
      Object.keys(BATCHES).join("|") +
      ">",
    exitCode: 1,
  };
}

if (isEntryPoint(import.meta.url)) {
  const { output, exitCode } = await main(process.argv.slice(2));
  process.stdout.write(`${output}\n`);
  process.exitCode = exitCode;
}
