/**
 * After a file edit: format that one file with its owning formatter
 * (clang-format for first-party C++, gdformat for first-party GDScript,
 * Prettier for web and docs). Never blocks
 * the edit; the format gates in `pnpm check` stay the authority. Cursor
 * `afterFileEdit`, Claude Code `PostToolUse`.
 *
 * @see ./policy.mjs
 */

import { clangFormat } from "../../core/scripts/toolchain.mjs";
import { resolvePnpm } from "../godot-bin.mjs";
import { pythonTool } from "../python-tools.mjs";
import { REPO_ROOT, mainIfInvoked, runCommand } from "./io.mjs";
import { formatterFor, normalizePath, pathOf } from "./policy.mjs";

const FORMAT_TIMEOUT_MS = 60_000;

export function defaultFormatDeps() {
  return {
    root: REPO_ROOT,
    run: runCommand,
    clangFormatPath: clangFormat,
    gdformatPath: () => pythonTool("gdformat"),
    pnpm: resolvePnpm(),
  };
}

export function formatFile({ client, payload }, deps = defaultFormatDeps()) {
  const raw =
    client === "claude" ? pathOf(payload.tool_input) : payload.file_path;
  const path = normalizePath(raw, deps.root);
  const formatter = formatterFor(path);
  if (formatter?.tool === "clang-format") {
    deps.run(deps.clangFormatPath(), formatter.args, {
      timeoutMs: FORMAT_TIMEOUT_MS,
    });
  } else if (formatter?.tool === "gdformat") {
    deps.run(deps.gdformatPath(), formatter.args, {
      timeoutMs: FORMAT_TIMEOUT_MS,
    });
  } else if (formatter?.tool === "prettier") {
    deps.run(
      deps.pnpm.command,
      [...deps.pnpm.prefix, "exec", "prettier", ...formatter.args],
      { timeoutMs: FORMAT_TIMEOUT_MS },
    );
  }
  return { output: undefined, exitCode: 0 };
}

await mainIfInvoked(import.meta.url, formatFile);
