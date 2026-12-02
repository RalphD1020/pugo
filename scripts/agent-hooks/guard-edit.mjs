/**
 * Before a file edit: deny added suppression markers (ZERO-TOLERANCE-001) and
 * ask before a protected policy file changes (ENG-POLICY-001). Cursor
 * `preToolUse` (Write, StrReplace, Delete), Claude Code `PreToolUse` (Edit,
 * Write, MultiEdit).
 *
 * @see ./policy.mjs
 */

import { REPO_ROOT, mainIfInvoked } from "./io.mjs";
import { addedTextOf, classifyEdit, normalizePath, pathOf } from "./policy.mjs";

export function guardEdit({ client, payload }, root = REPO_ROOT) {
  const toolInput = payload.tool_input ?? {};
  const path = normalizePath(pathOf(toolInput), root);
  const { decision, reason } = classifyEdit({
    path,
    addedText: addedTextOf(toolInput),
  });
  if (client === "claude") {
    if (decision === "allow") return { output: undefined, exitCode: 0 };
    return {
      output: {
        hookSpecificOutput: {
          hookEventName: "PreToolUse",
          permissionDecision: decision,
          permissionDecisionReason: reason,
        },
      },
      exitCode: 0,
    };
  }
  if (decision === "allow")
    return { output: { permission: "allow" }, exitCode: 0 };
  return {
    output: {
      permission: decision,
      user_message: reason,
      agent_message: reason,
    },
    exitCode: 0,
  };
}

await mainIfInvoked(import.meta.url, guardEdit);
