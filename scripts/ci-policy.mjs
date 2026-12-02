/**
 * Pure CI supply-chain and evidence policy (ENG-CI-001). `pnpm ci:check` applies
 * these rules to `.github/` beside actionlint; CI lanes apply the evidence rules
 * to their own reports. Each rule returns `{ file, line, message }` issues.
 *
 * Every workflow: third-party actions pinned to a full-length commit SHA with
 * a version comment, declared top-level permissions, `persist-credentials:
 * false` on every checkout, a timeout on every job, no `pull_request_target`,
 * and no untrusted event text (titles, bodies, branch names, commit messages)
 * interpolated into a `run:` script. Workflows an untrusted pull request runs
 * additionally get no write permission, no secrets and one always-running
 * `gate` job that fails unless every other job succeeded. A future trusted
 * deployment workflow may hold scoped write permission and environment
 * secrets without weakening those pull-request rules. Composite actions:
 * every download is digest-verified in its own step. Rules state security
 * outcomes; they are not a model of every workflow shape.
 *
 * @see ../docs/reference/tooling.md
 */

const SHA = /^[0-9a-f]{40}$/;
const USES = /^\s*(?:-\s+)?uses:\s*([^\s#]+)\s*(?:#\s*(\S.*))?$/;
const VERSION_COMMENT = /^v\d+(?:\.\d+){0,2}\b/;
const GATE = "gate";

function issue(file, line, message) {
  return { file, line, message };
}

export function splitLines(text) {
  return text.replace(/\r\n/g, "\n").split("\n");
}

function indentOf(line) {
  return line.length - line.trimStart().length;
}

function isBlank(line) {
  const trimmed = line.trim();
  return trimmed === "" || trimmed.startsWith("#");
}

/** The lines nested under the key at `index` (deeper indentation). */
function childLines(lines, index) {
  const keyIndent = indentOf(lines[index]);
  const children = [];
  for (let next = index + 1; next < lines.length; next += 1) {
    const line = lines[next];
    if (isBlank(line)) continue;
    if (indentOf(line) <= keyIndent) break;
    children.push({ line: next + 1, text: line });
  }
  return children;
}

/** Every list item under a `steps:` key as `{ line, text }`. */
export function stepBlocks(text) {
  const lines = splitLines(text);
  const blocks = [];
  lines.forEach((line, index) => {
    if (!/^\s*steps:\s*$/.test(line)) return;
    const keyIndent = indentOf(line);
    let current = null;
    for (let next = index + 1; next < lines.length; next += 1) {
      const entry = lines[next];
      if (isBlank(entry)) continue;
      const indent = indentOf(entry);
      const item = entry.trimStart().startsWith("- ");
      if (indent <= keyIndent && !item) break;
      if (item && (current === null || indent <= current.indent)) {
        current = { line: next + 1, indent, lines: [entry] };
        blocks.push(current);
      } else if (current === null) {
        break;
      } else {
        current.lines.push(entry);
      }
    }
  });
  return blocks.map((block) => ({
    line: block.line,
    text: block.lines.join("\n"),
  }));
}

/** Third-party `uses:` must be `owner/repo@<40-hex sha> # vX.Y.Z`. */
export function pinIssues(file, text) {
  const issues = [];
  splitLines(text).forEach((line, index) => {
    const match = USES.exec(line);
    if (!match || match[1].startsWith("./")) return;
    const ref = match[1];
    const sha = ref.includes("@") ? ref.slice(ref.lastIndexOf("@") + 1) : "";
    if (!SHA.test(sha)) {
      issues.push(
        issue(file, index + 1, `${ref} must be pinned to a full commit SHA`),
      );
    } else if (!VERSION_COMMENT.test(match[2] ?? "")) {
      issues.push(
        issue(file, index + 1, `${ref} needs a "# vX.Y.Z" version comment`),
      );
    }
  });
  return issues;
}

/** Whether an untrusted pull request can trigger the workflow. */
export function runsOnPullRequests(text) {
  return splitLines(text).some((line) =>
    /^\s*pull_request\s*:|^on:.*\bpull_request\b/.test(line),
  );
}

/** Declared top-level permissions; no `write` scope in pull-request workflows. */
export function permissionIssues(file, text) {
  const lines = splitLines(text);
  const issues = [];
  if (!lines.some((line) => /^permissions:/.test(line))) {
    issues.push(issue(file, 1, "workflow must declare top-level permissions"));
  }
  if (!runsOnPullRequests(text)) return issues;
  lines.forEach((line, index) => {
    const match = /^\s*permissions:\s*(\S*)/.exec(line);
    if (!match) return;
    if (match[1] === "write-all") {
      issues.push(issue(file, index + 1, "permissions: write-all"));
    }
    for (const child of childLines(lines, index)) {
      if (/:\s*write\s*$/.test(child.text)) {
        issues.push(
          issue(file, child.line, `write permission: ${child.text.trim()}`),
        );
      }
    }
  });
  return issues;
}

/** Every checkout step must set `persist-credentials: false`. */
export function checkoutIssues(file, text) {
  return stepBlocks(text)
    .filter((step) => /uses:\s*actions\/checkout@/.test(step.text))
    .filter((step) => !/persist-credentials:\s*false\b/.test(step.text))
    .map((step) =>
      issue(file, step.line, "checkout must set persist-credentials: false"),
    );
}

// Event fields an outside contributor controls (GitHub's script-injection list).
const UNTRUSTED_TEXT =
  /\$\{\{[^}]*\b(github\.head_ref|github\.event\.(pull_request|issue|comment|review|review_comment|discussion|pages|commits|head_commit)\b)/;

/** Line numbers (1-based) of `run:` script content, inline or block scalar. */
export function runScriptLines(text) {
  const lines = splitLines(text);
  const numbers = [];
  lines.forEach((line, index) => {
    if (!/^\s*(?:-\s+)?run:/.test(line)) return;
    numbers.push(index + 1);
    if (/run:\s*[|>]/.test(line)) {
      numbers.push(...childLines(lines, index).map((child) => child.line));
    }
  });
  return numbers;
}

/** Privileged triggers, secrets in pull-request workflows, script injection. */
export function triggerIssues(file, text) {
  const lines = splitLines(text);
  const pullRequest = runsOnPullRequests(text);
  const issues = [];
  lines.forEach((line, index) => {
    if (/\bpull_request_target\b/.test(line)) {
      issues.push(issue(file, index + 1, `privileged trigger: ${line.trim()}`));
    }
    if (pullRequest && /\$\{\{[^}]*\bsecrets\./.test(line)) {
      issues.push(
        issue(file, index + 1, "secrets are not passed to pull requests"),
      );
    }
  });
  for (const number of runScriptLines(text)) {
    if (UNTRUSTED_TEXT.test(lines[number - 1])) {
      issues.push(issue(file, number, "untrusted event text in a run script"));
    }
  }
  return issues;
}

/** Top-level jobs as `{ name, line, body }`. */
export function jobBlocks(text) {
  const lines = splitLines(text);
  const start = lines.findIndex((line) => /^jobs:\s*$/.test(line));
  if (start < 0) return [];
  return childLines(lines, start)
    .filter((child) => /^ {2}[A-Za-z0-9_-]+:\s*$/.test(child.text))
    .map((child) => ({
      name: child.text.trim().slice(0, -1),
      line: child.line,
      body: childLines(lines, child.line - 1)
        .map((entry) => entry.text)
        .join("\n"),
    }));
}

function needsOf(body) {
  const inline = /^\s{4}needs:\s*\[([^\]]*)\]/m.exec(body);
  if (inline) {
    return inline[1]
      .split(",")
      .map((name) => name.trim())
      .filter(Boolean);
  }
  const single = /^\s{4}needs:\s*([A-Za-z0-9_-]+)\s*$/m.exec(body);
  return single ? [single[1]] : [];
}

/**
 * Job timeouts; in pull-request workflows, one always-running gate that needs
 * every other job and fails on any failed, cancelled or skipped result.
 */
export function jobIssues(file, text) {
  const jobs = jobBlocks(text);
  const issues = jobs
    .filter((job) => !/^\s{4}timeout-minutes:\s*\d+/m.test(job.body))
    .map((job) =>
      issue(file, job.line, `job ${job.name} needs timeout-minutes`),
    );
  if (!runsOnPullRequests(text)) return issues;
  const gate = jobs.find((job) => job.name === GATE);
  if (!gate) {
    issues.push(issue(file, 1, `workflow needs a "${GATE}" job`));
    return issues;
  }
  if (!/^\s{4}if:\s*(\$\{\{\s*)?always\(\)/m.test(gate.body)) {
    issues.push(issue(file, gate.line, `${GATE} must run with if: always()`));
  }
  const needs = needsOf(gate.body);
  for (const job of jobs) {
    if (job.name !== GATE && !needs.includes(job.name)) {
      issues.push(issue(file, gate.line, `${GATE} must need ${job.name}`));
    }
  }
  for (const result of ["failure", "cancelled", "skipped"]) {
    if (!gate.body.includes(`contains(needs.*.result, '${result}')`)) {
      issues.push(issue(file, gate.line, `${GATE} must fail on ${result}`));
    }
  }
  return issues;
}

/** Composite action downloads verify a pinned digest in the same step. */
export function downloadIssues(file, text) {
  const issues = [];
  for (const step of stepBlocks(text)) {
    if (/Invoke-WebRequest|curl\s/.test(step.text)) {
      if (!/Get-FileHash|sha256sum|sha512sum/.test(step.text)) {
        issues.push(issue(file, step.line, "download without digest check"));
      }
    }
    if (/\bgit\b[^\n]*\s(clone|fetch)\s/.test(step.text)) {
      if (!/rev-parse/.test(step.text)) {
        issues.push(issue(file, step.line, "git fetch without commit check"));
      }
    }
  }
  return issues;
}

export function workflowIssues(file, text) {
  return [
    ...pinIssues(file, text),
    ...permissionIssues(file, text),
    ...checkoutIssues(file, text),
    ...triggerIssues(file, text),
    ...jobIssues(file, text),
  ];
}

export function actionIssues(file, text) {
  return [
    ...pinIssues(file, text),
    ...checkoutIssues(file, text),
    ...triggerIssues(file, text),
    ...downloadIssues(file, text),
  ];
}

/**
 * A lane's report is evidence only if it is present and passing, every check
 * in the trusted `required` manifest ran and passed (whatever the report says
 * about itself), and it was produced fresh (no task cache) by this job.
 */
export function reportIssues(report, { notBefore, required }) {
  if (report === null) return ["report is missing"];
  const issues = [];
  if (report.result !== "PASS") issues.push(`result is ${report.result}`);
  const steps = new Map((report.steps ?? []).map((step) => [step.name, step]));
  for (const name of required) {
    const step = steps.get(name);
    if (!step) issues.push(`${name}: did not run`);
    else if (!step.ok) issues.push(`${name}: failed`);
  }
  if (report.evidence !== "fresh") issues.push("evidence is not fresh");
  if (!(Date.parse(report.generatedAt) >= notBefore)) {
    issues.push("report predates this job");
  }
  return issues;
}
