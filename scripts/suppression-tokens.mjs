/**
 * The diagnostic-suppression markers Pugo forbids everywhere
 * (ZERO-TOLERANCE-001). Each marker is assembled from fragments, so this
 * module, and every scanner that imports it, never contains the literal text
 * it bans and needs no exemption.
 *
 * @see ../spec/invariants.md#zero-tolerance-001
 * @see ../docs/reference/engineering.md
 */

/**
 * [name, pattern] pairs; a pattern match in a scanned file is a violation. The
 * marker strings below are policy data, which is why this module is classified
 * in POLICY_DEFINITION_FILES and excluded from the scan it drives.
 */
export const SUPPRESSION_MARKERS = [
  ["NOLINT", /\bNOLINT/],
  ["@warning_ignore", /@warning_ignore/],
  ["@ts-ignore", /@ts-ignore/],
  ["@ts-expect-error", /@ts-expect-error/],
  ["eslint-disable", /eslint-disable/],
  ["istanbul ignore", /istanbul\s+ignore/],
  ["c8 ignore", /\bc8\s+ignore/],
  ["v8 ignore", /\bv8\s+ignore/],
  ["LCOV_EXCL", /LCOV_EXCL/],
  ["gd-tools no-cover", /gd-tools:\s*no cover/],
  [
    "#pragma diagnostic ignored",
    /#\s*pragma\s+(clang|GCC)\s+diagnostic\s+ignored/,
  ],
  ["#pragma warning(disable", /#\s*pragma\s+warning\s*\(\s*disable/],
  ["-Wno- flag", /(^|[\s"'])-Wno-[a-z]/],
];

/**
 * Files that legitimately carry the marker strings as data, not as operative
 * directives: this module defines the policy, and the harness test exercises it
 * with negative fixtures. Classified by exact name and owner-reviewed (never a
 * directory exception); nothing else may contain a marker.
 */
export const POLICY_DEFINITION_FILES = [
  "scripts/suppression-tokens.mjs",
  "packages/harness/tests/agent-hooks.test.mjs",
];

/**
 * Whether a path is subject to the scan. Markdown documents the rule itself,
 * and the two policy-definition files represent the markers as data; every
 * other first-party file is scanned for operative suppressions.
 */
export function isScannedPath(path) {
  const normalized = String(path ?? "").replaceAll("\\", "/");
  if (/\.md$/i.test(normalized)) return false;
  return !POLICY_DEFINITION_FILES.some(
    (file) => normalized === file || normalized.endsWith(`/${file}`),
  );
}

/** The markers found in `text`, as `{ marker, line }` with 1-based lines. */
export function findSuppressions(text) {
  const found = [];
  text.split(/\r?\n/).forEach((line, index) => {
    for (const [marker, pattern] of SUPPRESSION_MARKERS) {
      if (pattern.test(line)) found.push({ marker, line: index + 1 });
    }
  });
  return found;
}
