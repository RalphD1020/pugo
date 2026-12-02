// Behavioral tests for measured GDScript coverage (COVERAGE-001). LCOV text is
// synthesized from known records (ARRANGE), one fact is perturbed (PERTURB),
// the pure evaluator runs (ACT) and the verdict names the exact gap (ASSERT).
// The collector itself is qualified at run time against CALIBRATION.
import assert from "node:assert/strict";
import { test } from "node:test";

import {
  CALIBRATION,
  SHARD_LIMIT,
  calibrationIssues,
  evaluate,
  hasExecutableCode,
  parseLcov,
  shard,
  toResPath,
} from "../../../scripts/gdscript-coverage.mjs";

const ROOT = "C:/Temp/coverage/project";

function lcov(file, { lines = {}, functions = {}, branches = {} }) {
  return [
    "TN:",
    `SF:${file}`,
    ...Object.keys(functions).map((name, index) => `FN:${index + 1},${name}`),
    ...Object.entries(functions).map(
      ([name, wasHit]) => `FNDA:${wasHit ? 1 : 0},${name}`,
    ),
    ...Object.entries(branches).flatMap(([line, arms]) =>
      arms.map((wasHit, arm) => `BRDA:${line},0,${arm},${wasHit ? 1 : "-"}`),
    ),
    ...Object.entries(lines).map(
      ([line, wasHit]) => `DA:${line},${wasHit ? 3 : 0}`,
    ),
    "LF:0",
    "end_of_record",
  ].join("\n");
}

const calibrationText = (truth = CALIBRATION) =>
  lcov(`${ROOT}/tests/harness/coverage_calibration.gd`, truth);

test("shards respect the collector's per-session file limit", () => {
  const files = Array.from(
    { length: 45 },
    (_, index) => `res://src/f${index}.gd`,
  );
  assert.equal(SHARD_LIMIT, 20);
  assert.deepEqual(
    shard(files).map((group) => group.length),
    [20, 20, 5],
  );
  assert.deepEqual(shard(files).flat(), files);
  assert.deepEqual(shard([]), []);
});

test("executable code is decided from source, not from the collector", () => {
  assert.equal(
    hasExecutableCode(
      'class_name Ids\nconst A := 1\nconst C := Color("#fff")\n## var b = 2\n',
    ),
    false,
  );
  assert.equal(
    hasExecutableCode("static func f() -> int:\n\treturn 1\n"),
    true,
  );
  assert.equal(hasExecutableCode("var count: int = 0\n"), true);
  assert.equal(hasExecutableCode("@onready var label := $Label\n"), true);
  assert.equal(hasExecutableCode("var declared_only: int\n"), false);
});

test("LCOV paths map into res:// only inside the project", () => {
  assert.equal(toResPath("res://src/a.gd", ROOT), "res://src/a.gd");
  assert.equal(
    toResPath("c:\\temp\\coverage\\project\\src\\a.gd", `${ROOT}/`),
    "res://src/a.gd",
  );
  assert.equal(toResPath("C:/elsewhere/a.gd", ROOT), null);
});

test("records come from raw DA/FN/FNDA/BRDA lines, not collector totals", () => {
  const text = [
    "DA:1,1",
    "SF:C:/elsewhere/outside.gd",
    "DA:2,1",
    "end_of_record",
    "SF:res://src/a.gd",
    "FN:4,never",
    "FN:8,called",
    "FNDA:2,called",
    "BRDA:5,0,0,1",
    "BRDA:5,0,1,-",
    "BRDA:5,0,2,0",
    "DA:5,4",
    "DA:6,0",
    "LH:99",
    "end_of_record",
  ].join("\r\n");
  const records = parseLcov(text, ROOT);
  assert.deepEqual(
    [...records.keys()],
    ["C:/elsewhere/outside.gd", "res://src/a.gd"],
  );
  assert.deepEqual(records.get("res://src/a.gd"), {
    lines: { 5: true, 6: false },
    functions: { never: false, called: true },
    branches: { 5: [true, false, false] },
  });
});

test("every inventory script is measured, declaration-only, unmeasured or invalid", () => {
  const records = parseLcov(
    [
      lcov(`${ROOT}/src/full.gd`, {
        lines: { 3: true },
        functions: { run: true },
        branches: { 3: [true, true] },
      }),
      lcov(`${ROOT}/src/gaps.gd`, {
        lines: { 3: true, 4: false },
        functions: { run: true, idle: false },
        branches: { 3: [true, false] },
      }),
      lcov(`${ROOT}/src/empty.gd`, { functions: { run: true } }),
      lcov(`${ROOT}/src/consts_reported.gd`, { lines: { 2: true } }),
      lcov(`${ROOT}/tests/ignored.gd`, { lines: { 1: false } }),
    ].join("\n"),
    ROOT,
  );
  const inventory = [
    "res://src/full.gd",
    "res://src/gaps.gd",
    "res://src/missing.gd",
    "res://src/empty.gd",
    "res://src/consts.gd",
    "res://src/consts_reported.gd",
  ];
  const declarationOnly = new Set([
    "res://src/consts.gd",
    "res://src/consts_reported.gd",
  ]);
  const result = evaluate(inventory, records, { declarationOnly });
  assert.equal(result.ok, false);
  assert.deepEqual(
    [
      result.passing,
      result.measured,
      result.noExecutableCode,
      result.unmeasured,
      result.invalid,
    ],
    [2, 2, 1, 1, 2],
  );
  assert.equal(result.branches, "verified");
  assert.deepEqual(result.lineTotals, { found: 3, hit: 2 });
  assert.deepEqual(result.functionTotals, { found: 3, hit: 2 });
  assert.deepEqual(result.branchTotals, { found: 4, hit: 3 });
  assert.deepEqual(
    result.rows.map((row) => [row.status, row.ok, row.missed]),
    [
      ["measured", true, []],
      ["measured", false, ["line 4", "function idle", "branch 3"]],
      ["unmeasured", false, ["not measured"]],
      ["invalid", false, ["no executable lines reported"]],
      ["no-executable-code", true, []],
      [
        "invalid",
        false,
        ["collector reported lines in a declaration-only script"],
      ],
    ],
  );
  const unverified = evaluate(["res://src/gaps.gd"], records, {
    branchesVerified: false,
  });
  assert.equal(unverified.branches, "unverified");
  assert.deepEqual(unverified.rows[0].missed, ["line 4", "function idle"]);
  assert.equal(evaluate(["res://src/full.gd"], records).ok, true);
  assert.equal(evaluate([], records).ok, false);
});

test("calibration separates collector integrity from branch reliability", () => {
  assert.deepEqual(calibrationIssues(parseLcov(calibrationText(), ROOT)), {
    collector: [],
    branches: [],
  });
  assert.deepEqual(calibrationIssues(new Map()), {
    collector: ["res://tests/harness/coverage_calibration.gd was not reported"],
    branches: [],
  });
  const drifted = parseLcov(
    calibrationText({
      lines: { ...CALIBRATION.lines, 55: true, 999: true },
      functions: { ...CALIBRATION.functions, never_called: true },
      branches: {
        ...CALIBRATION.branches,
        37: [true, false],
        94: [true, false],
      },
    }),
    ROOT,
  );
  assert.deepEqual(calibrationIssues(drifted), {
    collector: [
      "line 55: expected false, got true",
      "line 999: expected undefined, got true",
      "function never_called: expected false, got true",
    ],
    branches: [
      "branch 37: expected [true,true], got [true,false]",
      "branch 94: expected undefined, got [true,false]",
      "branch 94: now measured; review the 100% definition",
    ],
  });
});
