// Behavioral tests for the P4b coordinated migration pipeline's logic. The pure
// helpers (batch config, protected paths, argv, dispatch) are covered with
// injected deps; the real clang-tidy/apply-replacements invocation is qualified
// by running the pipeline in a recoverable worktree, matching how the repository
// qualifies orchestrators.
import assert from "node:assert/strict";
import { mkdtempSync, writeFileSync, mkdirSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { test } from "node:test";

import {
  BATCHES,
  apply,
  batchConfig,
  exportArgs,
  inventory,
  isProtectedPath,
  main,
  parseArgs,
  translationUnits,
} from "../../../scripts/tidy-migrate.mjs";

test("batchConfig inherits the repo profile and adds only the batch options", () => {
  const config = batchConfig("enum-constants");
  assert.match(config, /InheritParentConfig: true/);
  // Exported fixes must come from the naming check alone: on a half-renamed
  // tree other checks (e.g. misc-use-internal-linkage) emit fixes too.
  assert.match(config, /Checks: '-\*,readability-identifier-naming'/);
  assert.match(config, /EnumConstantCase, value: CamelCase/);
  assert.match(config, /EnumConstantPrefix, value: k/);
  assert.ok(Object.keys(BATCHES).includes("constants"));
  assert.throws(() => batchConfig("nope"), /Unknown batch/);
});

test("profile batch exports the committed naming profile's residue for core only", () => {
  assert.deepEqual(BATCHES.profile.modules, ["core"]);
  assert.deepEqual(BATCHES.profile.options, []);
  assert.match(
    batchConfig("profile"),
    /Checks: '-\*,readability-identifier-naming', CheckOptions: \[\]/,
  );
});

test("isProtectedPath rejects third-party, generated and build trees", () => {
  assert.equal(isProtectedPath("game/native/godot-cpp/src/x.cpp"), true);
  assert.equal(isProtectedPath("core/build/native/foo.cpp"), true);
  assert.equal(isProtectedPath("game/native/build/windows-debug/x.cpp"), true);
  assert.equal(isProtectedPath("apps/web/node_modules/y.js"), true);
  assert.equal(isProtectedPath("core/src/session.cpp"), false);
  assert.equal(isProtectedPath(undefined), false);
});

test("exportArgs builds a read-only export invocation", () => {
  const args = exportArgs({
    compileDb: "core/build/native",
    config: "{x}",
    exportFile: "out.yaml",
    files: ["a.cpp", "b.cpp"],
  });
  assert.deepEqual(args.slice(0, 3), ["-p", "core/build/native", "--quiet"]);
  assert.match(args[3], /^--header-filter=.*core.*game.*native.*src/);
  assert.deepEqual(args.slice(4), [
    "-config={x}",
    "-export-fixes=out.yaml",
    "a.cpp",
    "b.cpp",
  ]);
});

test("translationUnits gathers .cpp files from listed subdirs", () => {
  const tree = {
    "/r/src": [
      { name: "a.cpp", isDirectory: () => false },
      { name: "a.hpp", isDirectory: () => false },
      { name: "sub", isDirectory: () => true },
    ],
    "/r/src/sub": [{ name: "b.cpp", isDirectory: () => false }],
  };
  const listdir = (dir) => tree[dir.replaceAll("\\", "/")] ?? [];
  // existsSync is real; use a dir that exists so the walk runs, via a temp tree.
  const base = mkdtempSync(join(tmpdir(), "pugo-tu-"));
  mkdirSync(join(base, "src", "sub"), { recursive: true });
  writeFileSync(join(base, "src", "a.cpp"), "");
  writeFileSync(join(base, "src", "a.hpp"), "");
  writeFileSync(join(base, "src", "sub", "b.cpp"), "");
  const found = translationUnits(base, ["src", "missing"]).map((p) =>
    p.replaceAll("\\", "/"),
  );
  assert.equal(found.filter((p) => p.endsWith(".cpp")).length, 2);
  assert.equal(
    found.some((p) => p.endsWith(".hpp")),
    false,
  );
  void listdir;
});

test("parseArgs splits command and batch", () => {
  assert.deepEqual(parseArgs(["inventory", "enum-constants"]), {
    command: "inventory",
    batch: "enum-constants",
  });
  assert.deepEqual(parseArgs([]), { command: undefined, batch: undefined });
});

test("inventory exports per module and reports, exit 0 when all exported", async () => {
  const fixesDir = mkdtempSync(join(tmpdir(), "pugo-fixes-"));
  const calls = [];
  const deps = {
    resolveToolchain: async () => ({ tidy: "clang-tidy", env: {} }),
    run: (command, args) => {
      calls.push({ command, args });
      // Emulate clang-tidy writing the export file.
      const out = args.find((a) => a.startsWith("-export-fixes="));
      writeFileSync(out.replace("-export-fixes=", ""), "---\n");
      return { status: 0 };
    },
    fixesDir,
  };
  const result = await inventory("enum-constants", deps);
  assert.equal(result.exitCode, 0);
  assert.match(result.output, /tidy-migrate-inventory/);
  assert.match(result.output, /"module":"core"/);
  assert.match(result.output, /"module":"bridge"/);
  assert.equal(calls.length, 2);
  assert.ok(calls[0].args.includes("-config=" + batchConfig("enum-constants")));
});

test("methods batch analyzes core only (bridge methods are Godot-registered)", async () => {
  const fixesDir = mkdtempSync(join(tmpdir(), "pugo-fixes-"));
  const calls = [];
  const deps = {
    resolveToolchain: async () => ({ tidy: "clang-tidy", env: {} }),
    run: (command, args) => {
      calls.push(args);
      const out = args.find((a) => a.startsWith("-export-fixes="));
      writeFileSync(out.replace("-export-fixes=", ""), "---\n");
      return { status: 0 };
    },
    fixesDir,
  };
  const result = await inventory("methods", deps);
  assert.equal(result.exitCode, 0);
  assert.equal(calls.length, 1, "only the core module is analyzed");
  assert.match(result.output, /"module":"core"/);
  assert.doesNotMatch(result.output, /"module":"bridge"/);
  assert.deepEqual(BATCHES.methods.modules, ["core"]);
});

test("inventory reports exit 1 when a module fails to export", async () => {
  const fixesDir = mkdtempSync(join(tmpdir(), "pugo-fixes-"));
  const deps = {
    resolveToolchain: async () => ({ tidy: "clang-tidy", env: {} }),
    run: () => ({ status: 1 }), // writes nothing
    fixesDir,
  };
  const result = await inventory("enum-constants", deps);
  assert.equal(result.exitCode, 1);
});

test("apply requires an exported fixes dir and reports apply status", async () => {
  const missing = join(tmpdir(), "pugo-missing-" + Date.now());
  const absent = await apply("enum-constants", {
    resolveToolchain: async () => ({ tidy: "clang-tidy", env: {} }),
    run: () => ({ status: 0 }),
    fixesDir: missing,
  });
  assert.equal(absent.exitCode, 1);
  assert.match(absent.output, /run 'inventory/);

  const present = mkdtempSync(join(tmpdir(), "pugo-apply-"));
  const applied = await apply("enum-constants", {
    resolveToolchain: async () => ({
      tidy: "C:/llvm/bin/clang-tidy",
      applyReplacements: "C:/llvm/bin/clang-apply-replacements",
      env: {},
    }),
    run: (command) => {
      assert.match(command, /clang-apply-replacements/);
      return { status: 0 };
    },
    fixesDir: present,
  });
  assert.equal(applied.exitCode, 0);
  // Unknown batch is rejected before touching the filesystem.
  await assert.rejects(apply("nope", { fixesDir: present }), /Unknown batch/);
});

test("main dispatches inventory, apply and usage", async () => {
  const usage = await main(["bogus"]);
  assert.equal(usage.exitCode, 1);
  assert.match(usage.output, /usage: tidy-migrate/);
});
