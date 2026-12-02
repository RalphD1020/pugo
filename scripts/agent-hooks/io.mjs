/**
 * Hook process glue shared by every entry script: read the client's JSON from
 * stdin, run a pure handler, print its JSON and exit with its code. The client
 * (`cursor` or `claude`) is the first argument.
 *
 * @see ./policy.mjs
 */

import { spawnSync } from "node:child_process";
import { resolve } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

export const REPO_ROOT = resolve(
  fileURLToPath(new URL("../..", import.meta.url)),
);

/** Parse a hook payload; an empty or invalid payload becomes `{}`. */
export function parsePayload(text) {
  try {
    const value = JSON.parse(String(text ?? ""));
    return value !== null && typeof value === "object" ? value : {};
  } catch {
    return {};
  }
}

/** Run a command synchronously from the repository root. */
export function runCommand(command, args, { timeoutMs, shell = false } = {}) {
  const result = spawnSync(command, args, {
    cwd: REPO_ROOT,
    encoding: "utf8",
    shell,
    timeout: timeoutMs,
    windowsHide: true,
  });
  return {
    status: result.status,
    timedOut: result.error?.code === "ETIMEDOUT",
    output: `${result.stdout ?? ""}${result.stderr ?? ""}`,
  };
}

/** Read all of stdin as text. */
export async function readStdin(stream) {
  let text = "";
  stream.setEncoding("utf8");
  for await (const chunk of stream) text += chunk;
  return text;
}

/** Whether the module at `moduleUrl` is the process entry point. */
export function isEntryPoint(moduleUrl, proc = process) {
  const entry = proc.argv[1] ? pathToFileURL(resolve(proc.argv[1])).href : "";
  return entry === moduleUrl;
}

/**
 * Run a synchronous command-line `main(args)` returning `{ output, exitCode }`
 * when the module at `moduleUrl` is the process entry point; returns whether it
 * ran. For scripts (not hook handlers) that still want a testable `main`.
 */
export function cliIfInvoked(moduleUrl, main, proc = process) {
  if (!isEntryPoint(moduleUrl, proc)) return false;
  const { output, exitCode } = main(proc.argv.slice(2));
  if (output !== undefined) proc.stdout.write(`${output}\n`);
  proc.exitCode = exitCode;
  return true;
}

/**
 * Run `handler` when the module at `moduleUrl` is the process entry point.
 * Returns whether it ran.
 */
export async function mainIfInvoked(moduleUrl, handler, proc = process) {
  if (!isEntryPoint(moduleUrl, proc)) return false;
  const client = proc.argv[2] === "claude" ? "claude" : "cursor";
  const payload = parsePayload(await readStdin(proc.stdin));
  const { output, exitCode } = handler({ client, payload });
  if (output !== undefined) proc.stdout.write(`${JSON.stringify(output)}\n`);
  proc.exitCode = exitCode;
  return true;
}
