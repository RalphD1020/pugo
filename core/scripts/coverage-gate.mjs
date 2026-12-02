/**
 * COVERAGE-001 gate for the C++ core over an `llvm-cov export -summary-only`
 * report: every inventory source must be present with instrumented functions
 * and lines, and every metric (lines, functions, regions, branches) must be
 * covered == count as integers. No rounding, no averaging across files.
 * A malformed or empty report fails. Files outside core/src and core/include
 * (tests, system headers) are not product code and are not gated.
 *
 * @see ../../docs/reference/testing.md
 */

import { relative } from "node:path";

export const METRICS = ["lines", "functions", "regions", "branches"];
const PRODUCT = /^core\/(src|include)\//;

function repoPath(filename, root) {
  return relative(root, filename).replaceAll("\\", "/");
}

/**
 * `product` selects the first-party files gated even when absent from the
 * inventory (the core by default; the GDExtension bridge passes its own).
 */
export function evaluateCoverage(report, inventory, root, product = PRODUCT) {
  const problems = [];
  const files = report?.data?.[0]?.files;
  if (!Array.isArray(files) || files.length === 0) {
    return {
      ok: false,
      problems: ["coverage report is empty or malformed"],
      checked: [],
    };
  }
  if (inventory.length === 0) problems.push("coverage inventory is empty");
  const byPath = new Map(
    files.map((file) => [repoPath(String(file.filename), root), file]),
  );
  const checked = [
    ...new Set([
      ...inventory,
      ...[...byPath.keys()].filter((p) => product.test(p)),
    ]),
  ];
  for (const path of checked) {
    const summary = byPath.get(path)?.summary;
    if (!summary) {
      problems.push(`${path}: missing from coverage report`);
      continue;
    }
    if (
      inventory.includes(path) &&
      (!(summary.functions?.count > 0) || !(summary.lines?.count > 0))
    ) {
      problems.push(`${path}: no instrumented functions or lines`);
    }
    for (const metric of METRICS) {
      const value = summary[metric];
      if (
        !value ||
        !Number.isInteger(value.count) ||
        !Number.isInteger(value.covered)
      ) {
        problems.push(`${path}: ${metric} not reported`);
      } else if (value.covered !== value.count) {
        problems.push(`${path}: ${metric} ${value.covered}/${value.count}`);
      }
    }
  }
  return { ok: problems.length === 0, problems, checked: checked.sort() };
}
