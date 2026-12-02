/**
 * Shared agent-hook policy for Cursor and Claude Code. Pure functions: the
 * entry scripts only translate each client's JSON. Hooks are a convenience and
 * a safeguard; the repository harness and CI stay the authority.
 *
 * @see ../../docs/reference/tooling.md
 * @see ../../spec/invariants.md#git-001
 * @see ../../spec/invariants.md#eng-policy-001
 */

import { findSuppressions, isScannedPath } from "../suppression-tokens.mjs";

/** Shell commands agents may not run (GIT-001 and destructive operations). */
const DENIED_SHELL = [
  [/\bgit\s+commit\b/, "Agents never commit; the human commits (GIT-001)."],
  [/\bgit\s+push\b/, "Agents never push (GIT-001)."],
  [/\bgit\s+rebase\b/, "Agents never rewrite history (GIT-001)."],
  [/\bgit\s+reset\s+--hard\b/, "A hard reset can destroy uncommitted work."],
  [/\bgit\s+clean\s+-[a-z]*f/, "git clean can destroy uncommitted work."],
  [
    /\bgit\s+(checkout|restore)\s+(--\s+)?\.(\s|$)/,
    "Discarding all working-tree changes can destroy uncommitted work.",
  ],
  [/--no-verify\b/, "Bypassing commit hooks is not allowed."],
  [
    /\b(rm\s+-[a-z]*r[a-z]*f?|Remove-Item\b[^|;]*-Recurse)[^|;]*(\s|["'\\/])(core|game|apps|scripts|docs|spec|examples|packages|\.impl|\.git)(["'\\/\s]|$)/i,
    "Recursive deletion of repository source trees is not allowed.",
  ],
];

/** Files whose change needs explicit approval (ENG-POLICY-001). */
const PROTECTED_FILES = [
  /(^|\/)\.clang-(tidy|format)$/,
  /(^|\/)\.clang-format-ignore$/,
  /(^|\/)gdlintrc$/,
  /(^|\/)gdformatrc$/,
  /(^|\/)\.markdownlint[\w.-]*$/,
  /(^|\/)spec\/invariants\.md$/,
  /(^|\/)\.github\/workflows\//,
  /(^|\/)\.cursor\/hooks\.json$/,
  /(^|\/)\.claude\/settings\.json$/,
  /(^|\/)scripts\/agent-hooks\//,
  /(^|\/)scripts\/suppression-tokens\.mjs$/,
  /(^|\/)\.pre-commit-config\.yaml$/,
  /(^|\/)coverage-gate\.mjs$/,
  /(^|\/)check-coverage-manifest\.mjs$/,
  /(^|\/)vitest\.config\.[cm]?[jt]s$/,
  /(^|\/)CMakeLists\.txt$/,
  /(^|\/)CMakePresets\.json$/,
  /(^|\/)project\.godot$/,
  /(^|\/)export_presets\.cfg$/,
  /(^|\/)suite_manifest\.json$/,
];

/** The verdict for a shell command: `{ decision: "allow" | "deny", reason }`. */
export function classifyShell(command) {
  const text = String(command ?? "");
  for (const [pattern, reason] of DENIED_SHELL) {
    if (pattern.test(text)) return { decision: "deny", reason };
  }
  return { decision: "allow", reason: "" };
}

/** Repository-relative, forward-slash form of a path. */
export function normalizePath(path, root) {
  const forward = String(path ?? "").replaceAll("\\", "/");
  const base = String(root ?? "")
    .replaceAll("\\", "/")
    .replace(/\/$/, "");
  if (base && forward.toLowerCase().startsWith(`${base.toLowerCase()}/`)) {
    return forward.slice(base.length + 1);
  }
  return forward;
}

/**
 * The verdict for an edit: deny added suppression markers, ask before a
 * protected policy file changes, otherwise allow.
 */
export function classifyEdit({ path, addedText }) {
  if (isScannedPath(path)) {
    const found = findSuppressions(addedText ?? "");
    if (found.length > 0) {
      const markers = [...new Set(found.map((item) => item.marker))].join(", ");
      return {
        decision: "deny",
        reason: `Suppression markers are forbidden (ZERO-TOLERANCE-001): ${markers}. Fix the finding instead.`,
      };
    }
  }
  if (PROTECTED_FILES.some((pattern) => pattern.test(path))) {
    return {
      decision: "ask",
      reason: `${path} is a protected policy file (ENG-POLICY-001); changing it needs explicit approval and a stated reason.`,
    };
  }
  return { decision: "allow", reason: "" };
}

/** The repository formatter command for a path, or null when none applies. */
export function formatterFor(path) {
  if (
    /^(core\/(src|include|tests)|game\/native\/src)\/.+\.(cpp|hpp)$/.test(path)
  ) {
    return { tool: "clang-format", args: ["-i", path] };
  }
  if (/^game\/(?!native\/|addons\/|\.godot\/).+\.gd$/.test(path)) {
    return { tool: "gdformat", args: [path] };
  }
  if (
    /\.(ts|tsx|js|mjs|cjs|json|md|css|ya?ml)$/.test(path) &&
    !/(^|\/)(node_modules|dist|\.next|\.godot|godot-cpp)\//.test(path) &&
    !/^\.impl\//.test(path)
  ) {
    return { tool: "prettier", args: ["--write", "--ignore-unknown", path] };
  }
  return null;
}

/** The text an edit tool call adds, across Cursor and Claude Code inputs. */
export function addedTextOf(toolInput) {
  const input = toolInput ?? {};
  const parts = [
    input.contents,
    input.content,
    input.new_string,
    input.newString,
  ];
  for (const edit of Array.isArray(input.edits) ? input.edits : []) {
    parts.push(edit?.new_string, edit?.newString);
  }
  return parts.filter((part) => typeof part === "string").join("\n");
}

/** The edited path of an edit tool call, across Cursor and Claude Code inputs. */
export function pathOf(toolInput) {
  const input = toolInput ?? {};
  return input.file_path ?? input.path ?? input.target_file ?? "";
}

/** The last `lines` lines of a command's output, for a follow-up message. */
export function tail(text, lines) {
  return String(text ?? "")
    .trimEnd()
    .split(/\r?\n/)
    .slice(-lines)
    .join("\n");
}
