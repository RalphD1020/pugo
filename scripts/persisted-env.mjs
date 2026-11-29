/**
 * The environment a freshly opened terminal would have.
 *
 * On Windows, installers and `setx` write variables to the registry, but a
 * terminal (or IDE) opened earlier keeps its old snapshot, so tools installed
 * since then are invisible to it. `withPersistedEnv` fills in variables that
 * are missing from the process and appends persisted PATH entries the process
 * does not have yet. Values already in the process always win. On other
 * platforms the process environment is returned unchanged.
 *
 * @see ../docs/reference/tooling.md
 */

import { spawnSync } from "node:child_process";

const REGISTRY_ENVIRONMENTS = [
  "HKLM\\SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment",
  "HKCU\\Environment",
];

function pathKey(env) {
  return Object.keys(env).find((key) => key.toLowerCase() === "path") ?? "PATH";
}

function expand(value, env) {
  return value.replace(/%([^%]+)%/g, (whole, name) => {
    const key = Object.keys(env).find(
      (k) => k.toLowerCase() === name.toLowerCase(),
    );
    return key ? env[key] : whole;
  });
}

function readRegistryEnvironment(hive) {
  const result = spawnSync("reg", ["query", hive], { encoding: "utf8" });
  const values = {};
  if (result.status !== 0) return values;
  for (const line of result.stdout.split(/\r?\n/)) {
    const match = /^\s+(\S+)\s+REG_(?:EXPAND_)?SZ\s+(.*)$/.exec(line);
    if (match) values[match[1]] = match[2];
  }
  return values;
}

/**
 * Read a variable by name. Windows variable names are case-insensitive, and a
 * copied environment loses `process.env`'s case-insensitive lookup (Python
 * launchers, for example, pass `PROGRAMFILES(X86)`).
 */
export function envValue(env, name) {
  if (process.platform !== "win32") return env[name];
  const key = Object.keys(env).find(
    (k) => k.toLowerCase() === name.toLowerCase(),
  );
  return key === undefined ? undefined : env[key];
}

export function withPersistedEnv(base = process.env) {
  if (process.platform !== "win32") return { ...base };
  const env = { ...base };
  const key = pathKey(env);
  const current = new Set(
    (env[key] ?? "")
      .split(";")
      .filter(Boolean)
      .map((entry) => entry.toLowerCase()),
  );
  const extraPath = [];
  for (const hive of REGISTRY_ENVIRONMENTS) {
    for (const [name, raw] of Object.entries(readRegistryEnvironment(hive))) {
      const value = expand(raw, env);
      if (name.toLowerCase() === "path") {
        for (const entry of value.split(";").filter(Boolean)) {
          if (!current.has(entry.toLowerCase())) {
            current.add(entry.toLowerCase());
            extraPath.push(entry);
          }
        }
      } else if (
        !Object.keys(env).some((k) => k.toLowerCase() === name.toLowerCase())
      ) {
        env[name] = value;
      }
    }
  }
  if (extraPath.length > 0) {
    env[key] = [env[key], ...extraPath].filter(Boolean).join(";");
  }
  return env;
}
