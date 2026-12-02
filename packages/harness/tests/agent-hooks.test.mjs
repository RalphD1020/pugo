// Behavioral tests for the shared agent-hook policy and its Cursor / Claude
// Code adapters. Suppression markers are assembled from fragments so this
// file itself never contains one (ZERO-TOLERANCE-001).
import assert from "node:assert/strict";
import { Readable } from "node:stream";
import { test } from "node:test";
import { pathToFileURL } from "node:url";
import { resolve } from "node:path";

import {
  POLICY_DEFINITION_FILES,
  SUPPRESSION_MARKERS,
  findSuppressions,
  isScannedPath,
} from "../../../scripts/suppression-tokens.mjs";
import {
  addedTextOf,
  classifyEdit,
  classifyShell,
  formatterFor,
  normalizePath,
  pathOf,
  tail,
} from "../../../scripts/agent-hooks/policy.mjs";
import {
  REPO_ROOT,
  cliIfInvoked,
  isEntryPoint,
  mainIfInvoked,
  parsePayload,
  readStdin,
  runCommand,
} from "../../../scripts/agent-hooks/io.mjs";
import { guardShell } from "../../../scripts/agent-hooks/guard-shell.mjs";
import { guardEdit } from "../../../scripts/agent-hooks/guard-edit.mjs";
import {
  defaultFormatDeps,
  formatFile,
} from "../../../scripts/agent-hooks/format-file.mjs";
import {
  MAX_FOLLOW_UPS,
  STOP_CHECK_TIMEOUT_MS,
  defaultStopDeps,
  stopCheck,
} from "../../../scripts/agent-hooks/stop-check.mjs";
import {
  DOCTOR_TIMEOUT_MS,
  defaultSessionDeps,
  sessionStart,
} from "../../../scripts/agent-hooks/session-start.mjs";

// These marker strings are negative-test fixtures (data), which is why this
// file is classified in POLICY_DEFINITION_FILES and excluded from the scan.
// They are never operative directives; no string is fragmented to evade a scan.
const TIDY_SUPPRESSION = "// NOLINT";
const GD_IGNORE = '@warning_ignore("unused")';
const NO_WARN_FLAG = "set(FLAGS -Wno-shadow)";

function recorder(result) {
  const calls = [];
  return {
    calls,
    run: (command, args, options) => {
      calls.push({ command, args, options });
      return result;
    },
  };
}

const PNPM = { command: "node", prefix: ["pnpm.cjs"] };

test("every forbidden marker is detected and markdown documents the rule", () => {
  // ARRANGE: one operative-form sample per marker, as data (see note above).
  const samples = [
    TIDY_SUPPRESSION,
    GD_IGNORE,
    "// @ts-ignore",
    "// @ts-expect-error",
    "/* eslint-disable */",
    "/* istanbul ignore next */",
    "/* c8 ignore next */",
    "/* v8 ignore next */",
    "// LCOV_EXCL_LINE",
    "# gd-tools: no cover",
    '#pragma clang diagnostic ignored "-Wshadow"',
    "#pragma warning(disable: 4996)",
    NO_WARN_FLAG,
  ];
  // ACT
  const found = findSuppressions(samples.join("\n"));
  // ASSERT: each line yields exactly its marker, in order.
  assert.equal(samples.length, SUPPRESSION_MARKERS.length);
  assert.deepEqual(
    found.map((item) => item.line),
    samples.map((_, index) => index + 1),
  );
  assert.deepEqual(findSuppressions("const value = 1; // plain comment"), []);
  assert.equal(isScannedPath("docs/reference/engineering.md"), false);
  assert.equal(isScannedPath("core/src/session.cpp"), true);
  // The two policy-definition files carry markers as data and are not scanned;
  // every other first-party file is, so a marker there is caught.
  for (const file of POLICY_DEFINITION_FILES) {
    assert.equal(isScannedPath(file), false, file);
    assert.equal(isScannedPath(`C:/repo/${file}`), false, file);
  }
  assert.equal(isScannedPath("scripts/check-integrity.mjs"), true);
  assert.equal(isScannedPath("game/scripts/lint.mjs"), true);
  assert.equal(isScannedPath(undefined), true);
});

test("shell guard denies history rewrites and destructive commands, allows ordinary work", () => {
  const denied = [
    "git commit -m wip",
    "git push origin main",
    "git rebase -i HEAD~2",
    "git reset --hard HEAD",
    "git clean -fdx",
    "git checkout -- .",
    "git restore .",
    "pnpm pre-commit --no-verify",
    "rm -rf core/src",
    "Remove-Item -Recurse -Force game",
  ];
  for (const command of denied) {
    assert.equal(classifyShell(command).decision, "deny", command);
    assert.notEqual(classifyShell(command).reason, "");
  }
  for (const command of [
    "git status",
    "git diff",
    "pnpm check",
    "rm -rf core/build-tmp-x/../out",
  ]) {
    assert.equal(
      classifyShell(command).decision,
      command.startsWith("rm") ? "deny" : "allow",
      command,
    );
  }
  assert.equal(
    classifyShell("Remove-Item -Recurse $env:TEMP\\probe").decision,
    "allow",
  );
  assert.equal(classifyShell(undefined).decision, "allow");
});

test("edit guard denies suppressions, asks for protected files, allows the rest", () => {
  // ARRANGE / ACT / ASSERT across the three verdicts.
  const denied = classifyEdit({
    path: "core/src/session.cpp",
    addedText: `int x; ${TIDY_SUPPRESSION}`,
  });
  assert.equal(denied.decision, "deny");
  assert.match(denied.reason, /ZERO-TOLERANCE-001/);
  // Markdown may describe the markers.
  assert.equal(
    classifyEdit({ path: "docs/x.md", addedText: TIDY_SUPPRESSION }).decision,
    "allow",
  );
  for (const path of [
    "core/.clang-tidy",
    ".clang-format",
    "spec/invariants.md",
    ".github/workflows/ci.yml",
    "game/project.godot",
    "core/CMakeLists.txt",
    "scripts/agent-hooks/policy.mjs",
  ]) {
    assert.equal(classifyEdit({ path, addedText: "x" }).decision, "ask", path);
  }
  assert.equal(
    classifyEdit({ path: "game/src/app/home_screen.gd", addedText: "pass" })
      .decision,
    "allow",
  );
  assert.equal(
    classifyEdit({ path: "game/src/a.gd", addedText: undefined }).decision,
    "allow",
  );
});

test("path helpers normalize client inputs", () => {
  assert.equal(
    normalizePath("C:\\repo\\core\\src\\a.cpp", "C:\\repo"),
    "core/src/a.cpp",
  );
  assert.equal(normalizePath("c:/REPO/x.md", "C:\\repo\\"), "x.md");
  assert.equal(normalizePath("other/x.md", "C:\\repo"), "other/x.md");
  assert.equal(normalizePath(undefined, undefined), "");
  assert.equal(pathOf({ file_path: "a" }), "a");
  assert.equal(pathOf({ path: "b" }), "b");
  assert.equal(pathOf({ target_file: "c" }), "c");
  assert.equal(pathOf(undefined), "");
  assert.equal(
    addedTextOf({
      contents: "a",
      content: "b",
      new_string: "c",
      newString: "d",
      edits: [{ new_string: "e" }, { newString: "f" }, null],
    }),
    "a\nb\nc\nd\ne\nf",
  );
  assert.equal(addedTextOf(undefined), "");
  assert.equal(tail("1\n2\n3\n", 2), "2\n3");
  assert.equal(tail(undefined, 2), "");
});

test("formatter selection follows ownership", () => {
  assert.deepEqual(formatterFor("core/src/session.cpp"), {
    tool: "clang-format",
    args: ["-i", "core/src/session.cpp"],
  });
  assert.equal(
    formatterFor("game/native/src/convert.hpp").tool,
    "clang-format",
  );
  assert.equal(formatterFor("game/native/godot-cpp/src/x.cpp"), null);
  assert.equal(formatterFor("apps/web/src/app/page.tsx").tool, "prettier");
  assert.equal(formatterFor("docs/reference/tooling.md").tool, "prettier");
  assert.equal(formatterFor(".impl/INDEX.md"), null);
  assert.equal(formatterFor("apps/web/node_modules/x/index.js"), null);
  assert.deepEqual(formatterFor("game/src/app/home_screen.gd"), {
    tool: "gdformat",
    args: ["game/src/app/home_screen.gd"],
  });
  assert.equal(formatterFor("game/addons/x/plugin.gd"), null);
  assert.equal(formatterFor("game/native/x.gd"), null);
});

test("guard-shell speaks both clients", () => {
  assert.deepEqual(
    guardShell({ client: "cursor", payload: { command: "git status" } }),
    { output: { permission: "allow" }, exitCode: 0 },
  );
  const cursorDeny = guardShell({
    client: "cursor",
    payload: { command: "git commit -m x" },
  });
  assert.equal(cursorDeny.output.permission, "deny");
  assert.match(cursorDeny.output.agent_message, /GIT-001/);
  assert.deepEqual(
    guardShell({
      client: "claude",
      payload: { tool_input: { command: "ls" } },
    }),
    { output: undefined, exitCode: 0 },
  );
  const claudeDeny = guardShell({
    client: "claude",
    payload: { tool_input: { command: "git push" } },
  });
  assert.equal(claudeDeny.output.hookSpecificOutput.permissionDecision, "deny");
  assert.equal(guardShell({ client: "claude", payload: {} }).output, undefined);
});

test("guard-edit speaks both clients", () => {
  const root = "C:\\repo";
  const cursorAsk = guardEdit(
    {
      client: "cursor",
      payload: {
        tool_input: { path: "C:\\repo\\spec\\invariants.md", new_string: "x" },
      },
    },
    root,
  );
  assert.equal(cursorAsk.output.permission, "ask");
  assert.deepEqual(
    guardEdit(
      {
        client: "cursor",
        payload: { tool_input: { path: "game/src/a.gd", contents: "pass" } },
      },
      root,
    ).output,
    { permission: "allow" },
  );
  const claudeDeny = guardEdit(
    {
      client: "claude",
      payload: {
        tool_input: { file_path: "game/src/a.gd", content: GD_IGNORE },
      },
    },
    root,
  );
  assert.equal(claudeDeny.output.hookSpecificOutput.permissionDecision, "deny");
  assert.equal(
    guardEdit(
      {
        client: "claude",
        payload: {
          tool_input: { file_path: "game/src/a.gd", content: "pass" },
        },
      },
      root,
    ).output,
    undefined,
  );
  assert.equal(
    guardEdit({ client: "cursor", payload: {} }, root).output.permission,
    "allow",
  );
  assert.equal(
    guardEdit({ client: "cursor", payload: {} }).output.permission,
    "allow",
  );
});

test("format-file runs the owning formatter and never blocks", () => {
  const rec = recorder({ status: 0, timedOut: false, output: "" });
  const deps = {
    root: "C:\\repo",
    run: rec.run,
    clangFormatPath: () => "clang-format.exe",
    gdformatPath: () => "gdformat.exe",
    pnpm: PNPM,
  };
  assert.deepEqual(
    formatFile(
      {
        client: "cursor",
        payload: { file_path: "C:\\repo\\core\\src\\a.cpp" },
      },
      deps,
    ),
    { output: undefined, exitCode: 0 },
  );
  formatFile(
    { client: "claude", payload: { tool_input: { file_path: "docs/a.md" } } },
    deps,
  );
  formatFile(
    { client: "cursor", payload: { file_path: "game/src/a.gd" } },
    deps,
  );
  formatFile({ client: "cursor", payload: { file_path: "README.txt" } }, deps);
  assert.deepEqual(
    rec.calls.map((call) => call.command),
    ["clang-format.exe", "node", "gdformat.exe"],
  );
  assert.deepEqual(rec.calls[2].args, ["game/src/a.gd"]);
  assert.deepEqual(rec.calls[1].args, [
    "pnpm.cjs",
    "exec",
    "prettier",
    "--write",
    "--ignore-unknown",
    "docs/a.md",
  ]);
  const defaults = defaultFormatDeps();
  assert.equal(defaults.root, REPO_ROOT);
  assert.equal(typeof defaults.clangFormatPath, "function");
  assert.match(defaults.gdformatPath(), /gdformat/);
});

test("stop-check continues only on a failing gate and bounds its loops", () => {
  const pass = {
    ...recorder({ status: 0, timedOut: false, output: "ok" }),
    pnpm: PNPM,
  };
  assert.deepEqual(
    stopCheck(
      { client: "cursor", payload: { status: "completed", loop_count: 0 } },
      pass,
    ),
    { output: {}, exitCode: 0 },
  );
  assert.equal(pass.calls[0].options.timeoutMs, STOP_CHECK_TIMEOUT_MS);
  assert.deepEqual(pass.calls[0].args, ["pnpm.cjs", "check:changed"]);
  assert.equal(
    stopCheck({ client: "claude", payload: {} }, pass).output,
    undefined,
  );

  const fail = {
    ...recorder({ status: 1, timedOut: false, output: "FAIL  Lint\nline" }),
    pnpm: PNPM,
  };
  const cursor = stopCheck(
    { client: "cursor", payload: { status: "completed", loop_count: 0 } },
    fail,
  );
  assert.match(cursor.output.followup_message, /exited 1[\s\S]*FAIL {2}Lint/);
  const claude = stopCheck(
    { client: "claude", payload: { stop_hook_active: false } },
    fail,
  );
  assert.equal(claude.output.decision, "block");

  const slow = {
    ...recorder({ status: null, timedOut: true, output: "" }),
    pnpm: PNPM,
  };
  assert.match(
    stopCheck({ client: "cursor", payload: {} }, slow).output.followup_message,
    /timed out/,
  );

  const never = {
    ...recorder({ status: 1, timedOut: false, output: "" }),
    pnpm: PNPM,
  };
  assert.deepEqual(
    stopCheck(
      { client: "cursor", payload: { loop_count: MAX_FOLLOW_UPS } },
      never,
    ),
    { output: {}, exitCode: 0 },
  );
  assert.deepEqual(
    stopCheck({ client: "cursor", payload: { status: "aborted" } }, never),
    { output: {}, exitCode: 0 },
  );
  assert.equal(
    stopCheck({ client: "claude", payload: { stop_hook_active: true } }, never)
      .output,
    undefined,
  );
  assert.equal(never.calls.length, 0);
  assert.equal(typeof defaultStopDeps().run, "function");
});

test("session-start reports the toolchain and standing context", () => {
  const pass = {
    ...recorder({ status: 0, timedOut: false, output: "" }),
    pnpm: PNPM,
  };
  const cursor = sessionStart({ client: "cursor" }, pass);
  assert.match(
    cursor.output.additional_context,
    /GIT-001[\s\S]*doctor --quick passed/,
  );
  assert.equal(pass.calls[0].options.timeoutMs, DOCTOR_TIMEOUT_MS);
  assert.deepEqual(pass.calls[0].args, ["pnpm.cjs", "doctor", "--quick"]);
  const broken = {
    ...recorder({ status: 1, timedOut: false, output: "Godot missing" }),
    pnpm: PNPM,
  };
  assert.match(
    sessionStart({ client: "claude" }, broken).output.hookSpecificOutput
      .additionalContext,
    /exited 1[\s\S]*Godot missing/,
  );
  const slow = {
    ...recorder({ status: null, timedOut: true, output: "" }),
    pnpm: PNPM,
  };
  assert.match(
    sessionStart({ client: "cursor" }, slow).output.additional_context,
    /timed out/,
  );
  assert.equal(typeof defaultSessionDeps().pnpm.command, "string");
});

test("every hook module is under test (no unmeasured file)", async () => {
  const { readdirSync } = await import("node:fs");
  const tested = [
    "format-file.mjs",
    "guard-edit.mjs",
    "guard-shell.mjs",
    "io.mjs",
    "policy.mjs",
    "session-start.mjs",
    "stop-check.mjs",
  ];
  const present = readdirSync(resolve(REPO_ROOT, "scripts", "agent-hooks"))
    .filter((name) => name.endsWith(".mjs"))
    .sort();
  assert.deepEqual(present, tested);
});

test("every hook entry script loads and answers over a real subprocess", async () => {
  // Integration proof (not coverage): spawning the actual entry path catches a
  // module that fails to load or a broken protocol — the outage class — which a
  // pure-function test cannot. Each case stays fast (no formatter, no gate run).
  const { spawnSync } = await import("node:child_process");
  const run = (script, payload) => {
    const result = spawnSync(
      process.execPath,
      [resolve(REPO_ROOT, "scripts", "agent-hooks", script), "cursor"],
      { input: JSON.stringify(payload), encoding: "utf8", cwd: REPO_ROOT },
    );
    return {
      status: result.status,
      stdout: result.stdout.trim(),
      stderr: result.stderr,
    };
  };

  const allow = run("guard-shell.mjs", { command: "git status" });
  assert.equal(allow.status, 0, allow.stderr);
  assert.deepEqual(JSON.parse(allow.stdout), { permission: "allow" });

  const denied = run("guard-shell.mjs", { command: "git commit -m x" });
  assert.equal(denied.status, 0, denied.stderr);
  assert.equal(JSON.parse(denied.stdout).permission, "deny");

  const edit = run("guard-edit.mjs", {
    tool_input: { path: "core/src/x.cpp", new_string: "int x = 0;" },
  });
  assert.equal(edit.status, 0, edit.stderr);
  assert.deepEqual(JSON.parse(edit.stdout), { permission: "allow" });

  // format-file on a path it does not own writes nothing and exits clean.
  const format = run("format-file.mjs", { file_path: "README.txt" });
  assert.equal(format.status, 0, format.stderr);
  assert.equal(format.stdout, "");

  // stop-check short-circuits at the loop limit without running the gate.
  const stop = run("stop-check.mjs", { loop_count: MAX_FOLLOW_UPS });
  assert.equal(stop.status, 0, stop.stderr);
  assert.deepEqual(JSON.parse(stop.stdout), {});
});

test("io helpers parse payloads, run commands and dispatch only as the entry point", async () => {
  assert.deepEqual(parsePayload('{"a":1}'), { a: 1 });
  assert.deepEqual(parsePayload("not json"), {});
  assert.deepEqual(parsePayload("null"), {});
  assert.deepEqual(parsePayload(undefined), {});

  const ok = runCommand(process.execPath, ["-e", "process.stdout.write('hi')"]);
  assert.deepEqual(ok, { status: 0, timedOut: false, output: "hi" });
  const slow = runCommand(
    process.execPath,
    ["-e", "setTimeout(() => {}, 5000)"],
    { timeoutMs: 200 },
  );
  assert.equal(slow.timedOut, true);
  const missing = runCommand("pugo-no-such-command", [], {});
  assert.equal(missing.timedOut, false);
  assert.notEqual(missing.status, 0);

  assert.equal(await readStdin(Readable.from(["ab", "c"])), "abc");

  const moduleUrl = pathToFileURL(resolve("entry.mjs")).href;
  const written = [];
  const fakeProc = (argv, input) => ({
    argv,
    stdin: Readable.from([input]),
    stdout: { write: (text) => written.push(text) },
    exitCode: undefined,
  });
  const notEntry = fakeProc(["node", "other.mjs"], "{}");
  assert.equal(
    await mainIfInvoked(moduleUrl, () => assert.fail("must not run"), notEntry),
    false,
  );
  assert.equal(
    await mainIfInvoked(
      moduleUrl,
      () => assert.fail("must not run"),
      fakeProc(["node"], "{}"),
    ),
    false,
  );

  const seen = [];
  const handler = (input) => {
    seen.push(input);
    return {
      output: input.client === "claude" ? undefined : { ok: true },
      exitCode: input.client === "claude" ? 2 : 0,
    };
  };
  const cursorProc = fakeProc(["node", "entry.mjs", "cursor"], '{"x":1}');
  assert.equal(await mainIfInvoked(moduleUrl, handler, cursorProc), true);
  const claudeProc = fakeProc(["node", "entry.mjs", "claude"], "");
  assert.equal(await mainIfInvoked(moduleUrl, handler, claudeProc), true);
  assert.deepEqual(seen, [
    { client: "cursor", payload: { x: 1 } },
    { client: "claude", payload: {} },
  ]);
  assert.deepEqual(written, ['{"ok":true}\n']);
  assert.equal(cursorProc.exitCode, 0);
  assert.equal(claudeProc.exitCode, 2);
});

test("cliIfInvoked runs a main only as the entry point", () => {
  const moduleUrl = pathToFileURL(resolve("cli.mjs")).href;
  const proc = (argv) => ({
    argv,
    stdout: { write: (text) => proc.written.push(text) },
    exitCode: undefined,
  });
  proc.written = [];
  const notEntry = proc(["node", "other.mjs"]);
  assert.equal(isEntryPoint(moduleUrl, notEntry), false);
  assert.equal(
    cliIfInvoked(moduleUrl, () => assert.fail("must not run"), notEntry),
    false,
  );

  proc.written = [];
  const withOutput = proc(["node", "cli.mjs", "--flag"]);
  assert.equal(isEntryPoint(moduleUrl, withOutput), true);
  assert.equal(
    cliIfInvoked(
      moduleUrl,
      (args) => {
        assert.deepEqual(args, ["--flag"]);
        return { output: "done", exitCode: 3 };
      },
      withOutput,
    ),
    true,
  );
  assert.deepEqual(proc.written, ["done\n"]);
  assert.equal(withOutput.exitCode, 3);

  proc.written = [];
  const silent = proc(["node", "cli.mjs"]);
  cliIfInvoked(moduleUrl, () => ({ output: undefined, exitCode: 0 }), silent);
  assert.deepEqual(proc.written, []);
  assert.equal(silent.exitCode, 0);
});
