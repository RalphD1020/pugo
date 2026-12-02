/**
 * When the agent finishes: run the fast feedback gate (`pnpm check:changed`)
 * and, if it fails, ask the agent to continue with the failure summary. Loops
 * are bounded (Cursor `loop_limit`, Claude Code `stop_hook_active`). Cursor
 * `stop`, Claude Code `Stop`.
 *
 * @see ./policy.mjs
 * @see ../../docs/reference/tooling.md
 */

import { resolvePnpm } from "../godot-bin.mjs";
import { mainIfInvoked, runCommand } from "./io.mjs";
import { tail } from "./policy.mjs";

export const STOP_CHECK_TIMEOUT_MS = 300_000;
export const MAX_FOLLOW_UPS = 2;
const TAIL_LINES = 40;

export function defaultStopDeps() {
  return { run: runCommand, pnpm: resolvePnpm() };
}

function summary(result) {
  const cause = result.timedOut
    ? `timed out after ${STOP_CHECK_TIMEOUT_MS / 1000} s`
    : `exited ${result.status}`;
  return `pnpm check:changed ${cause}. Fix the failures before finishing (do not suppress or skip checks):\n${tail(result.output, TAIL_LINES)}`;
}

export function stopCheck({ client, payload }, deps = defaultStopDeps()) {
  const alreadyContinued =
    client === "claude"
      ? payload.stop_hook_active === true
      : Number(payload.loop_count ?? 0) >= MAX_FOLLOW_UPS;
  if (
    alreadyContinued ||
    (client === "cursor" && payload.status === "aborted")
  ) {
    return { output: client === "cursor" ? {} : undefined, exitCode: 0 };
  }
  const result = deps.run(
    deps.pnpm.command,
    [...deps.pnpm.prefix, "check:changed"],
    { timeoutMs: STOP_CHECK_TIMEOUT_MS },
  );
  if (result.status === 0 && !result.timedOut) {
    return { output: client === "cursor" ? {} : undefined, exitCode: 0 };
  }
  const message = summary(result);
  if (client === "claude") {
    return { output: { decision: "block", reason: message }, exitCode: 0 };
  }
  return { output: { followup_message: message }, exitCode: 0 };
}

await mainIfInvoked(import.meta.url, stopCheck);
