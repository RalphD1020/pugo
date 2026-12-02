/**
 * At session start: check the toolchain (`pnpm doctor --quick`) and give the
 * agent the standing context (where the plan lives, the harness commands and
 * GIT-001). Cursor `sessionStart`, Claude Code `SessionStart`.
 *
 * @see ./policy.mjs
 * @see ../../AGENTS.md
 */

import { resolvePnpm } from "../godot-bin.mjs";
import { mainIfInvoked, runCommand } from "./io.mjs";
import { tail } from "./policy.mjs";

export const DOCTOR_TIMEOUT_MS = 60_000;
const TAIL_LINES = 20;

const STANDING_CONTEXT = [
  "Pugo harness: read AGENTS.md, the scoped AGENTS.md of the area, and .impl/INDEX.md for the current plan step.",
  "Iterate with `pnpm check:changed`; before reporting completion run `pnpm check` and `pnpm test`.",
  "Never commit, push or rewrite history (GIT-001); never suppress a diagnostic (ZERO-TOLERANCE-001).",
].join("\n");

export function defaultSessionDeps() {
  return { run: runCommand, pnpm: resolvePnpm() };
}

export function sessionStart({ client }, deps = defaultSessionDeps()) {
  const result = deps.run(
    deps.pnpm.command,
    [...deps.pnpm.prefix, "doctor", "--quick"],
    { timeoutMs: DOCTOR_TIMEOUT_MS },
  );
  const doctor =
    result.status === 0 && !result.timedOut
      ? "Toolchain: pnpm doctor --quick passed."
      : `Toolchain problem (pnpm doctor --quick ${result.timedOut ? "timed out" : `exited ${result.status}`}); fix the environment before relying on gates:\n${tail(result.output, TAIL_LINES)}`;
  const context = `${STANDING_CONTEXT}\n${doctor}`;
  if (client === "claude") {
    return {
      output: {
        hookSpecificOutput: {
          hookEventName: "SessionStart",
          additionalContext: context,
        },
      },
      exitCode: 0,
    };
  }
  return { output: { additional_context: context }, exitCode: 0 };
}

await mainIfInvoked(import.meta.url, sessionStart);
