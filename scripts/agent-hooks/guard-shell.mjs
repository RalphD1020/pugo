/**
 * Before a shell command: deny commits, pushes, history rewrites and
 * destructive operations (GIT-001). Cursor `beforeShellExecution`, Claude Code
 * `PreToolUse` (Bash). Configured fail-closed.
 *
 * @see ./policy.mjs
 */

import { mainIfInvoked } from "./io.mjs";
import { classifyShell } from "./policy.mjs";

export function guardShell({ client, payload }) {
  const command =
    client === "claude" ? payload.tool_input?.command : payload.command;
  const { decision, reason } = classifyShell(command);
  if (client === "claude") {
    if (decision === "allow") return { output: undefined, exitCode: 0 };
    return {
      output: {
        hookSpecificOutput: {
          hookEventName: "PreToolUse",
          permissionDecision: "deny",
          permissionDecisionReason: reason,
        },
      },
      exitCode: 0,
    };
  }
  if (decision === "allow")
    return { output: { permission: "allow" }, exitCode: 0 };
  return {
    output: { permission: "deny", user_message: reason, agent_message: reason },
    exitCode: 0,
  };
}

await mainIfInvoked(import.meta.url, guardShell);
