#!/usr/bin/env node

/**
 * Tooling gate (TOOL-TEST-003): the C++ coverage gate refuses every
 * incomplete report shape TEST §2 names, and accepts only a complete one.
 * Pure Node; no compiler needed.
 *
 * @see ../../docs/reference/testing.md
 */

import { join } from "node:path";
import { evaluateCoverage } from "./coverage-gate.mjs";

const ROOT = join("C:", "repo");
const SRC = "core/src/sha256.cpp";

function full(count = 10) {
  return { count, covered: count };
}

function file(name, overrides = {}) {
  return {
    filename: join(ROOT, name),
    summary: {
      lines: full(),
      functions: full(2),
      regions: full(),
      branches: full(4),
      ...overrides,
    },
  };
}

function report(...files) {
  return { data: [{ files }] };
}

let failed = 0;
function expect(condition, message) {
  if (!condition) {
    failed++;
    console.error(`TOOL-TEST-003 ${message}`);
  }
}

const complete = evaluateCoverage(
  report(
    file(SRC),
    file("core/tests/main.cpp", { lines: { count: 9, covered: 1 } }),
  ),
  [SRC],
  ROOT,
);
expect(complete.ok, "a complete report passes (tests are not gated)");

expect(
  !evaluateCoverage(report(file("core/src/other.cpp")), [SRC], ROOT).ok,
  "a missing inventory file fails",
);
expect(
  !evaluateCoverage(
    report(file(SRC, { branches: { count: 4, covered: 3 } })),
    [SRC],
    ROOT,
  ).ok,
  "one uncovered branch fails",
);
expect(
  !evaluateCoverage(
    report(
      file(SRC, { lines: { count: 10000, covered: 9999, percent: 99.99 } }),
    ),
    [SRC],
    ROOT,
  ).ok,
  "99.99% is not 100%",
);
expect(
  !evaluateCoverage(
    report(
      file(SRC, {
        functions: { count: 0, covered: 0 },
        lines: { count: 0, covered: 0 },
      }),
    ),
    [SRC],
    ROOT,
  ).ok,
  "an uninstrumented (zero-denominator) source fails",
);
expect(!evaluateCoverage(report(), [SRC], ROOT).ok, "an empty report fails");
expect(!evaluateCoverage({}, [SRC], ROOT).ok, "a malformed report fails");
expect(
  !evaluateCoverage(report(file(SRC)), [], ROOT).ok,
  "an empty inventory fails",
);
const { regions: _dropped, ...noRegions } = file(SRC).summary;
expect(
  !evaluateCoverage(
    report({ filename: join(ROOT, SRC), summary: noRegions }),
    [SRC],
    ROOT,
  ).ok,
  "a missing metric fails",
);
expect(
  !evaluateCoverage(
    report(
      file(SRC),
      file("core/include/pugo/core/x.hpp", {
        regions: { count: 2, covered: 1 },
      }),
    ),
    [SRC],
    ROOT,
  ).ok,
  "an uncovered product header in the report fails",
);

if (failed > 0) {
  console.log(`PUGO_RESULT {"kind":"tool-test","passed":0,"failed":${failed}}`);
  process.exit(1);
}
console.log("TOOL-TEST-003 passed");
console.log('PUGO_RESULT {"kind":"tool-test","passed":1,"failed":0}');
