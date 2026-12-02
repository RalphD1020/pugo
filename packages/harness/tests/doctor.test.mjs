// Behavioral tests for the `pnpm doctor` toolchain report. The pure reporting
// logic is covered with injected probes; the real environment probes are
// qualified by a subprocess smoke of `--quick`, matching how the repository
// qualifies orchestrators (check/build/verify) rather than unit-mocking a
// machine toolchain.
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { resolve } from "node:path";
import { test } from "node:test";

import { msvcIdentity } from "../../../core/scripts/toolchain.mjs";
import { REPO_ROOT } from "../../../scripts/agent-hooks/io.mjs";
import {
  defaultProbes,
  doctorMain,
  pinnedNodeMajor,
  pinnedPnpm,
  runDoctor,
} from "../../../scripts/doctor.mjs";

test("pinned versions are read from the repository files", () => {
  assert.equal(pinnedNodeMajor(), 22);
  assert.match(pinnedPnpm(), /^\d+\.\d+\.\d+$/);
  assert.ok(defaultProbes().length > 0);
  assert.ok(
    defaultProbes().every(([, , probe]) => typeof probe === "function"),
  );
});

test("runDoctor reports passes, failures and respects quick scope", () => {
  const probes = [
    ["Quick pass", true, () => "ok"],
    ["Full pass", false, () => "ok-full"],
    [
      "Quick fail",
      true,
      () => {
        throw new Error("missing");
      },
    ],
  ];

  const full = runDoctor({ quick: false, probes });
  assert.equal(full.ok, false);
  assert.equal(full.results.length, 3);
  const fullResult = JSON.parse(full.lines.at(-1).replace("PUGO_RESULT ", ""));
  assert.deepEqual(fullResult, {
    kind: "doctor",
    mode: "full",
    probes: 3,
    failed: 1,
    passed: 0,
  });
  assert.match(full.lines[0], /^PASS {2}Quick pass: ok$/);
  assert.match(full.lines[2], /^FAIL {2}Quick fail: missing$/);

  const quick = runDoctor({
    quick: true,
    probes: [["Quick pass", true, () => "ok"]],
  });
  assert.equal(quick.ok, true);
  assert.equal(quick.results.length, 1);
});

test("doctorMain maps success and failure to exit codes", () => {
  const pass = doctorMain(["--quick"], {
    probes: [["P", true, () => "ok"]],
  });
  assert.equal(pass.exitCode, 0);
  assert.match(pass.output, /"failed":0/);

  const fail = doctorMain([], {
    probes: [
      [
        "P",
        false,
        () => {
          throw new Error("x");
        },
      ],
    ],
  });
  assert.equal(fail.exitCode, 1);
  assert.match(fail.output, /"failed":1/);
});

test("the MSVC identity records the ADR pin or fails closed on drift", () => {
  const env = {
    VCToolsVersion: "14.52.37025",
    WindowsSDKVersion: "10.0.26100.0\\",
    VSCMD_ARG_TGT_ARCH: "x64",
    VSCMD_VER: "18.12.1",
  };
  assert.equal(
    msvcIdentity(env),
    "Visual Studio 18.12.1, MSVC 14.52.37025, Windows SDK 10.0.26100.0, x64, image local",
  );
  assert.equal(
    msvcIdentity({
      ...env,
      VSCMD_VER: undefined,
      VisualStudioVersion: "18.0",
      ImageOS: "win25",
      ImageVersion: "20261130.1",
    }),
    "Visual Studio 18.0, MSVC 14.52.37025, Windows SDK 10.0.26100.0, x64, image win25 20261130.1",
  );
  assert.throws(
    () => msvcIdentity({ ...env, WindowsSDKVersion: undefined }),
    /no VCToolsVersion or WindowsSDKVersion/,
  );
  for (const drift of [
    { VCToolsVersion: "14.53.1" },
    { WindowsSDKVersion: "10.0.28000.0" },
    { VSCMD_VER: "17.14.0" },
    { VSCMD_ARG_TGT_ARCH: "x86" },
  ]) {
    assert.throws(
      () => msvcIdentity({ ...env, ...drift }),
      /ADR 0001 pins Visual Studio 18\.x, MSVC 14\.52, SDK 10\.0\.26100\.0, x64/,
      JSON.stringify(drift),
    );
  }
});

test("doctor --quick runs over a real subprocess and reports its scope", () => {
  const result = spawnSync(
    process.execPath,
    [resolve(REPO_ROOT, "scripts", "doctor.mjs"), "--quick"],
    { encoding: "utf8", cwd: REPO_ROOT },
  );
  assert.equal(result.status, 0, result.stderr);
  const line = result.stdout
    .trim()
    .split(/\r?\n/)
    .find((entry) => entry.startsWith("PUGO_RESULT"));
  const report = JSON.parse(line.replace("PUGO_RESULT ", ""));
  assert.equal(report.kind, "doctor");
  assert.equal(report.mode, "quick");
  assert.ok(report.probes >= 1);
});
