/**
 * Pure logic of measured GDScript coverage (COVERAGE-001): LCOV parsing,
 * sharding under the collector's per-session file limit, the per-file
 * classification and 100% evaluation over the source inventory, and collector
 * calibration. `game/scripts/gdcov.mjs` runs the collector and feeds these.
 *
 * Every inventory script is measured, no executable code (decided from its
 * source, never from the collector's silence), unmeasured or invalid. A
 * collector summary is never trusted: the gdcov trial silently stops tracking
 * past its file limit and still reports 100% for what it kept.
 *
 * @see ../docs/reference/testing.md
 * @see ../spec/invariants.md#coverage-001
 */

/** gdcov trial: files tracked per session before it silently stops. */
export const SHARD_LIMIT = 20;

const hit = (...lines) => Object.fromEntries(lines.map((line) => [line, true]));
const miss = (...lines) =>
  Object.fromEntries(lines.map((line) => [line, false]));

/**
 * The truth for `game/tests/harness/coverage_calibration.gd` after
 * `CoverageCalibration.exercise()`. Lines map to hit (true) or missed; branch
 * lines map to per-arm taken flags in source order (an `if` without `else`
 * still has a fall-through arm). `unmeasured` lists constructs with no branch
 * semantics in the expectation (loop conditions, ternary, short-circuit); a
 * collector that starts reporting them changes calibration and is reviewed.
 */
export const CALIBRATION = {
  file: "res://tests/harness/coverage_calibration.gd",
  lines: {
    ...hit(14, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32),
    ...hit(36, 37, 38, 40, 41, 45, 46, 47, 48, 52, 53, 54, 57, 58),
    ...miss(55, 62),
    ...hit(66, 67, 68, 69, 73, 74, 76, 77, 83, 84, 86, 87, 90),
    ...miss(75, 78, 79, 85, 89),
    ...hit(94, 98, 102, 103, 104, 105, 109, 110),
  },
  functions: {
    value: true,
    exercise: true,
    branch: true,
    guard: true,
    nested: true,
    never_called: false,
    loop: true,
    choose: true,
    chain: true,
    ternary: true,
    short_circuit: true,
    while_loop: true,
    lambda_call: true,
  },
  branches: {
    37: [true, true],
    46: [true, true],
    53: [true, false],
    54: [false, true],
    73: [false, true, false],
    84: [false, true],
    86: [true, false],
  },
  unmeasured: [30, 67, 94, 98, 103],
};

/** `files` in order, split into groups of at most `limit`. */
export function shard(files, limit = SHARD_LIMIT) {
  const shards = [];
  for (let start = 0; start < files.length; start += limit) {
    shards.push(files.slice(start, start + limit));
  }
  return shards;
}

/**
 * Whether a GDScript source has executable statements: a function body or a
 * variable initializer. Constants, enums, signals and declarations alone are
 * resolved at compile time and give coverage no denominator.
 */
export function hasExecutableCode(source) {
  return source
    .split(/\r?\n/)
    .some((line) =>
      /^\s*(static\s+)?func\b|^\s*(@\w+\s+)*(static\s+)?var\b[^#]*=/.test(line),
    );
}

/** `res://` path of an LCOV `SF:` path inside `projectRoot`, else null. */
export function toResPath(sourceFile, projectRoot) {
  const normalize = (path) => path.replaceAll("\\", "/").replace(/\/+$/, "");
  const file = normalize(sourceFile);
  if (file.startsWith("res://")) return file;
  const root = `${normalize(projectRoot)}/`;
  return file.toLowerCase().startsWith(root.toLowerCase())
    ? `res://${file.slice(root.length)}`
    : null;
}

/**
 * LCOV text → `Map<res path, { lines, functions, branches }>` from the raw
 * DA / FN / FNDA / BRDA records (never the collector's LF/LH totals):
 * `lines` line → hit, `functions` name → hit, `branches` line → arm flags.
 */
export function parseLcov(text, projectRoot) {
  const records = new Map();
  let current = null;
  for (const raw of text.split(/\r?\n/)) {
    const line = raw.trim();
    if (line.startsWith("SF:")) {
      const path = toResPath(line.slice(3), projectRoot) ?? line.slice(3);
      current = { lines: {}, functions: {}, branches: {} };
      records.set(path, current);
    } else if (current === null) {
      continue;
    } else if (line.startsWith("DA:")) {
      const [number, count] = line.slice(3).split(",");
      current.lines[Number(number)] = Number(count) > 0;
    } else if (line.startsWith("FN:")) {
      const name = line.slice(3).split(",")[1];
      current.functions[name] ??= false;
    } else if (line.startsWith("FNDA:")) {
      const [count, name] = line.slice(5).split(",");
      current.functions[name] = Number(count) > 0;
    } else if (line.startsWith("BRDA:")) {
      const [number, , , taken] = line.slice(5).split(",");
      const arms = (current.branches[Number(number)] ??= []);
      arms.push(taken !== "-" && Number(taken) > 0);
    } else if (line === "end_of_record") {
      current = null;
    }
  }
  return records;
}

function tally(flags) {
  const values = Object.values(flags).flat();
  return { found: values.length, hit: values.filter(Boolean).length };
}

function missed(record, branchesVerified) {
  return [
    ...Object.entries(record.lines)
      .filter(([, wasHit]) => !wasHit)
      .map(([number]) => `line ${number}`),
    ...Object.entries(record.functions)
      .filter(([, wasHit]) => !wasHit)
      .map(([name]) => `function ${name}`),
    ...(branchesVerified
      ? Object.entries(record.branches)
          .filter(([, arms]) => arms.some((wasHit) => !wasHit))
          .map(([number]) => `branch ${number}`)
      : []),
  ];
}

function classify(file, record, declarationOnly, branchesVerified) {
  if (declarationOnly) {
    return record && tally(record.lines).found > 0
      ? {
          file,
          status: "invalid",
          ok: false,
          missed: ["collector reported lines in a declaration-only script"],
        }
      : { file, status: "no-executable-code", ok: true, missed: [] };
  }
  if (!record)
    return { file, status: "unmeasured", ok: false, missed: ["not measured"] };
  const lines = tally(record.lines);
  if (lines.found === 0) {
    return {
      file,
      status: "invalid",
      ok: false,
      missed: ["no executable lines reported"],
    };
  }
  const gaps = missed(record, branchesVerified);
  return {
    file,
    status: "measured",
    lines,
    functions: tally(record.functions),
    branches: tally(record.branches),
    ok: gaps.length === 0,
    missed: gaps,
  };
}

/**
 * Per-file rows over the inventory and the overall verdict. `declarationOnly`
 * holds scripts with no executable code (decided by `hasExecutableCode`); when
 * `branchesVerified` is false, branch arms are reported but neither pass nor
 * fail a file, and the result says branches are unverified.
 */
export function evaluate(
  inventory,
  records,
  { declarationOnly = new Set(), branchesVerified = true } = {},
) {
  const rows = inventory.map((file) =>
    classify(
      file,
      records.get(file),
      declarationOnly.has(file),
      branchesVerified,
    ),
  );
  const sum = (key) =>
    rows.reduce(
      (total, row) => ({
        found: total.found + (row[key]?.found ?? 0),
        hit: total.hit + (row[key]?.hit ?? 0),
      }),
      { found: 0, hit: 0 },
    );
  const count = (status) => rows.filter((row) => row.status === status).length;
  return {
    ok: rows.length > 0 && rows.every((row) => row.ok),
    files: rows.length,
    passing: rows.filter((row) => row.ok).length,
    measured: count("measured"),
    noExecutableCode: count("no-executable-code"),
    unmeasured: count("unmeasured"),
    invalid: count("invalid"),
    branches: branchesVerified ? "verified" : "unverified",
    lineTotals: sum("lines"),
    functionTotals: sum("functions"),
    branchTotals: sum("branches"),
    rows,
  };
}

function differences(label, expected, actual) {
  const issues = [];
  const keys = new Set([...Object.keys(expected), ...Object.keys(actual)]);
  for (const key of [...keys].sort((a, b) =>
    a.localeCompare(b, "en", { numeric: true }),
  )) {
    const want = JSON.stringify(expected[key]);
    const got = JSON.stringify(actual[key]);
    if (want !== got) {
      issues.push(`${label} ${key}: expected ${want}, got ${got}`);
    }
  }
  return issues;
}

/**
 * The collector's calibration record against the truth: `collector` issues
 * (lines, functions, a missing record) invalidate the measurement; `branches`
 * issues leave lines and functions usable and mark branch coverage unverified.
 */
export function calibrationIssues(records, truth = CALIBRATION) {
  const record = records.get(truth.file);
  if (!record) {
    return { collector: [`${truth.file} was not reported`], branches: [] };
  }
  const branches = differences("branch", truth.branches, record.branches);
  for (const line of truth.unmeasured) {
    if (record.branches[line]) {
      branches.push(`branch ${line}: now measured; review the 100% definition`);
    }
  }
  return {
    collector: [
      ...differences("line", truth.lines, record.lines),
      ...differences("function", truth.functions, record.functions),
    ],
    branches,
  };
}
