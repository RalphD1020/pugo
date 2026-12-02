/**
 * The canonical list of `pnpm check` steps, in order. `scripts/check.mjs`
 * refuses to run a plan that differs from it, and the CI report verifier
 * compares the check report against this trusted list rather than anything
 * the report declares about itself, so adding a check is one edit here and in
 * the runner, never in a workflow.
 *
 * @see ./check.mjs
 * @see ./ci-policy.mjs
 */
export const REQUIRED_CHECKS = Object.freeze([
  "Environment / Godot version",
  "Environment / C++ toolchain",
  "Godot import scan",
  "Lint",
  "Format check",
  "Typecheck",
  "Docs",
  "Architecture",
  "Integrity",
  "Security",
  "CI workflows",
  "Tooling / harness gate",
]);
