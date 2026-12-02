#!/usr/bin/env node

/**
 * CI workflow validation and evidence gates (ENG-CI-001).
 *
 *   node scripts/ci-check.mjs              `pnpm ci:check`: policy + actionlint
 *   node scripts/ci-check.mjs install      `pnpm tools:ci`: pinned actionlint
 *   node scripts/ci-check.mjs check-report the check lane's report covers every
 *                                          check in check-manifest.mjs, passed,
 *                                          fresh, from this job
 *
 * Only `install` downloads (digest-verified); the check resolves the binary and
 * fails closed with the install instruction (ENG-TOOLCHAIN-001).
 *
 * @see ./ci-policy.mjs
 * @see ../docs/reference/tooling.md
 */

import { createHash } from "node:crypto";
import { spawnSync } from "node:child_process";
import {
  existsSync,
  mkdirSync,
  readdirSync,
  readFileSync,
  rmSync,
  writeFileSync,
} from "node:fs";
import { join, relative, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { REQUIRED_CHECKS } from "./check-manifest.mjs";
import { actionIssues, reportIssues, workflowIssues } from "./ci-policy.mjs";
import { ROOT } from "./reports.mjs";
import { PINS } from "./toolchain-pins.mjs";

export const ACTIONLINT_VERSION = PINS.actionlint.version;
const ACTIONLINT_ASSETS = {
  win32: {
    name: `actionlint_${ACTIONLINT_VERSION}_windows_amd64.zip`,
    sha256: PINS.actionlint.windowsZipSha256,
  },
  linux: {
    name: `actionlint_${ACTIONLINT_VERSION}_linux_amd64.tar.gz`,
    sha256: PINS.actionlint.linuxTarSha256,
  },
};
const TOOL_DIR = join(ROOT, ".tools", "actionlint");
const BINARY = join(
  TOOL_DIR,
  process.platform === "win32" ? "actionlint.exe" : "actionlint",
);

function asset() {
  const entry = ACTIONLINT_ASSETS[process.platform];
  if (!entry)
    throw new Error(`actionlint is not pinned for ${process.platform}`);
  return entry;
}

async function install() {
  const { name, sha256 } = asset();
  const url = `https://github.com/rhysd/actionlint/releases/download/v${ACTIONLINT_VERSION}/${name}`;
  const response = await fetch(url);
  if (!response.ok) throw new Error(`${url}: HTTP ${response.status}`);
  const bytes = Buffer.from(await response.arrayBuffer());
  const actual = createHash("sha256").update(bytes).digest("hex");
  if (actual !== sha256) {
    throw new Error(
      `${name} digest mismatch: expected ${sha256}, got ${actual}`,
    );
  }
  rmSync(TOOL_DIR, { recursive: true, force: true });
  mkdirSync(TOOL_DIR, { recursive: true });
  const archive = join(TOOL_DIR, name);
  writeFileSync(archive, bytes);
  const extract = spawnSync("tar", ["-xf", archive, "-C", TOOL_DIR], {
    stdio: "inherit",
  });
  rmSync(archive);
  if (extract.status !== 0 || !existsSync(BINARY)) {
    throw new Error(`could not extract ${name}`);
  }
  console.log(`actionlint ${ACTIONLINT_VERSION} installed in ${TOOL_DIR}.`);
}

/** The installed actionlint path after a version check; throws when absent. */
export function actionlint() {
  if (!existsSync(BINARY)) {
    throw new Error(
      `actionlint is not installed. Run \`pnpm tools:ci\` (pinned ${ACTIONLINT_VERSION}, digest-verified).`,
    );
  }
  const version = spawnSync(BINARY, ["-version"], { encoding: "utf8" });
  const actual = /^v?(\d+\.\d+\.\d+)/m.exec(version.stdout ?? "")?.[1];
  if (actual !== ACTIONLINT_VERSION) {
    throw new Error(
      `actionlint ${actual ?? "(unknown)"} found, ${ACTIONLINT_VERSION} pinned; run \`pnpm tools:ci\``,
    );
  }
  return BINARY;
}

function yamlFiles(dir, nameFilter) {
  if (!existsSync(dir)) return [];
  return readdirSync(dir, { recursive: true, withFileTypes: true })
    .filter((entry) => entry.isFile() && nameFilter(entry.name))
    .map((entry) => join(entry.parentPath, entry.name))
    .sort();
}

function check() {
  const workflows = yamlFiles(join(ROOT, ".github", "workflows"), (name) =>
    /\.ya?ml$/.test(name),
  );
  const actions = yamlFiles(join(ROOT, ".github", "actions"), (name) =>
    /^action\.ya?ml$/.test(name),
  );
  const display = (file) => relative(ROOT, file).replaceAll("\\", "/");
  const issues = [
    ...workflows.flatMap((file) =>
      workflowIssues(display(file), readFileSync(file, "utf8")),
    ),
    ...actions.flatMap((file) =>
      actionIssues(display(file), readFileSync(file, "utf8")),
    ),
  ];
  for (const found of issues) {
    console.error(`${found.file}:${found.line}: ${found.message}`);
  }
  // Optional linters are off so a runner with shellcheck and a developer
  // machine without it reach the same verdict.
  const lint = spawnSync(
    actionlint(),
    ["-no-color", "-shellcheck=", "-pyflakes=", ...workflows],
    {
      cwd: ROOT,
      encoding: "utf8",
    },
  );
  process.stdout.write(lint.stdout ?? "");
  process.stderr.write(lint.stderr ?? "");
  const ok = issues.length === 0 && lint.status === 0;
  console.log(
    `PUGO_RESULT ${JSON.stringify({
      kind: "ci",
      workflows: workflows.length,
      actions: actions.length,
      policyIssues: issues.length,
      actionlint: lint.status === 0 ? "pass" : "fail",
      passed: ok ? 1 : 0,
    })}`,
  );
  return ok;
}

function checkReport() {
  const path = join(ROOT, ".reports", "check", "latest.json");
  const data = existsSync(path) ? JSON.parse(readFileSync(path, "utf8")) : null;
  const issues = reportIssues(data, {
    notBefore: Date.parse(process.env.PUGO_JOB_STARTED ?? ""),
    required: REQUIRED_CHECKS,
  });
  for (const found of issues) console.error(`check report: ${found}`);
  return issues.length === 0;
}

if (
  process.argv[1] &&
  resolve(process.argv[1]) === fileURLToPath(import.meta.url)
) {
  const command = process.argv[2];
  try {
    let ok;
    if (command === undefined) ok = check();
    else if (command === "install") ok = (await install(), true);
    else if (command === "check-report") ok = checkReport();
    else
      throw new Error(
        `Unknown command: ${command}; use install or check-report`,
      );
    process.exitCode = ok ? 0 : 1;
  } catch (error) {
    console.error(error instanceof Error ? error.message : error);
    process.exitCode = 1;
  }
}
