// Behavioral tests for the CI supply-chain and evidence policy (ENG-CI-001).
// Each case starts from a valid fixture (ARRANGE), applies one perturbation
// (PERTURB), runs the policy (ACT) and asserts the exact rule that fires
// (ASSERT), so a rule that silently stops firing fails here, not in CI.
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { resolve } from "node:path";
import { test } from "node:test";

import { REPO_ROOT } from "../../../scripts/agent-hooks/io.mjs";
import { REQUIRED_CHECKS } from "../../../scripts/check-manifest.mjs";
import {
  actionIssues,
  jobBlocks,
  reportIssues,
  runScriptLines,
  stepBlocks,
  workflowIssues,
} from "../../../scripts/ci-policy.mjs";

const SHA = "3d3c42e5aac5ba805825da76410c181273ba90b1";
const GATE_IF =
  "if: contains(needs.*.result, 'failure') || contains(needs.*.result, 'cancelled') || contains(needs.*.result, 'skipped')";

const WORKFLOW = `name: CI
on:
  pull_request:
  push:
    branches: [main]
permissions:
  contents: read
jobs:
  build:
    runs-on: ubuntu-24.04
    timeout-minutes: 10
    steps:
      - uses: actions/checkout@${SHA} # v5.1.0
        with:
          persist-credentials: false
      # a comment between steps
      - uses: ./.github/actions/local

      - run: pnpm check
  gate:
    if: always()
    needs: [build]
    runs-on: ubuntu-24.04
    timeout-minutes: 5
    steps:
      - ${GATE_IF}
        run: exit 1
`;

const DEPLOY = `name: Deploy
on:
  workflow_run:
    workflows: [CI]
permissions:
  contents: read
  deployments: write
jobs:
  deploy:
    runs-on: ubuntu-24.04
    timeout-minutes: 10
    environment: production
    steps:
      - run: echo deploying \${{ github.event.workflow_run.head_sha }}
        env:
          TOKEN: \${{ secrets.DEPLOY_TOKEN }}
`;

const ACTION = `runs:
  using: composite
  steps:
    - uses: actions/setup-node@${SHA} # v5.0.0
    - name: Tool
      shell: pwsh
      run: |
        Invoke-WebRequest https://example.invalid/tool.zip -OutFile tool.zip
        if ((Get-FileHash tool.zip).Hash -ne $expected) { throw "digest" }
    - name: Repo
      shell: pwsh
      run: |
        git -C repo fetch --depth 1 origin $commit
        if ((git -C repo rev-parse HEAD) -ne $commit) { throw "commit" }
`;

const messages = (issues) => issues.map((found) => found.message);

test("the valid fixtures and the repository's own CI files pass", () => {
  assert.deepEqual(workflowIssues("ci.yml", WORKFLOW), []);
  assert.deepEqual(actionIssues("action.yml", ACTION), []);
  for (const [file, rule] of [
    [".github/workflows/ci.yml", workflowIssues],
    [".github/actions/setup-toolchain/action.yml", actionIssues],
  ]) {
    const text = readFileSync(resolve(REPO_ROOT, file), "utf8");
    assert.deepEqual(rule(file, text), [], file);
  }
});

test("third-party actions need a full SHA and a version comment", () => {
  const tag = WORKFLOW.replace(`@${SHA} # v5.1.0`, "@v5");
  assert.deepEqual(messages(workflowIssues("ci.yml", tag)), [
    "actions/checkout@v5 must be pinned to a full commit SHA",
  ]);
  const noRef = WORKFLOW.replace(`@${SHA} # v5.1.0`, "");
  assert.match(messages(workflowIssues("ci.yml", noRef))[0], /full commit SHA/);
  const noComment = WORKFLOW.replace(" # v5.1.0", "");
  assert.deepEqual(messages(workflowIssues("ci.yml", noComment)), [
    `actions/checkout@${SHA} needs a "# vX.Y.Z" version comment`,
  ]);
});

test("permissions are declared, and pull-request workflows never write", () => {
  const missing = WORKFLOW.replace("permissions:\n  contents: read\n", "");
  assert.deepEqual(messages(workflowIssues("ci.yml", missing)), [
    "workflow must declare top-level permissions",
  ]);
  const write = WORKFLOW.replace("contents: read", "contents: write");
  assert.deepEqual(messages(workflowIssues("ci.yml", write)), [
    "write permission: contents: write",
  ]);
  const writeAll = WORKFLOW.replace(
    "permissions:\n  contents: read",
    "permissions: write-all",
  );
  assert.deepEqual(messages(workflowIssues("ci.yml", writeAll)), [
    "permissions: write-all",
  ]);
  const readAll = WORKFLOW.replace(
    "permissions:\n  contents: read",
    "permissions: read-all",
  );
  assert.deepEqual(workflowIssues("ci.yml", readAll), []);
});

test("a trusted deployment workflow may hold scoped write and secrets", () => {
  assert.deepEqual(workflowIssues("deploy.yml", DEPLOY), []);
  const injected = DEPLOY.replace(
    "workflow_run.head_sha",
    "pull_request.title",
  );
  assert.deepEqual(messages(workflowIssues("deploy.yml", injected)), [
    "untrusted event text in a run script",
  ]);
});

test("checkout must not persist credentials", () => {
  const persisted = WORKFLOW.replace(
    "        with:\n          persist-credentials: false\n",
    "",
  );
  assert.deepEqual(messages(workflowIssues("ci.yml", persisted)), [
    "checkout must set persist-credentials: false",
  ]);
});

test("privileged triggers, pull-request secrets and script injection are refused", () => {
  const target = WORKFLOW.replace("  pull_request:", "  pull_request_target:");
  assert.deepEqual(messages(workflowIssues("ci.yml", target)), [
    "privileged trigger: pull_request_target:",
  ]);
  const secret = WORKFLOW.replace(
    "      - run: pnpm check",
    "      - run: pnpm check ${{ secrets.TOKEN }}",
  );
  assert.deepEqual(messages(workflowIssues("ci.yml", secret)), [
    "secrets are not passed to pull requests",
  ]);
  const inline = secret.replace(
    "on:\n  pull_request:\n  push:\n    branches: [main]\n",
    "on: [pull_request]\n",
  );
  assert.deepEqual(messages(workflowIssues("ci.yml", inline)), [
    "secrets are not passed to pull requests",
  ]);
  const block = WORKFLOW.replace(
    "      - run: pnpm check",
    "      - run: |\n          echo start\n          echo ${{ github.head_ref }}",
  );
  assert.deepEqual(messages(workflowIssues("ci.yml", block)), [
    "untrusted event text in a run script",
  ]);
  const metadata = WORKFLOW.replace(
    "      - run: pnpm check",
    "      - if: github.event.pull_request.draft == false\n        run: pnpm check",
  );
  assert.deepEqual(workflowIssues("ci.yml", metadata), []);
  assert.deepEqual(
    runScriptLines("steps:\n  - run: >\n      a\n      b\n"),
    [2, 3, 4],
  );
});

test("every job has a timeout; pull-request workflows need a failing gate", () => {
  const noTimeout = WORKFLOW.replace("    timeout-minutes: 10\n", "");
  assert.deepEqual(messages(workflowIssues("ci.yml", noTimeout)), [
    "job build needs timeout-minutes",
  ]);
  const noGate = WORKFLOW.slice(0, WORKFLOW.indexOf("  gate:"));
  assert.deepEqual(messages(workflowIssues("ci.yml", noGate)), [
    'workflow needs a "gate" job',
  ]);
  const conditional = WORKFLOW.replace("    if: always()\n", "");
  assert.deepEqual(messages(workflowIssues("ci.yml", conditional)), [
    "gate must run with if: always()",
  ]);
  const expression = WORKFLOW.replace("if: always()", "if: ${{ always() }}");
  assert.deepEqual(workflowIssues("ci.yml", expression), []);
  const single = WORKFLOW.replace("needs: [build]", "needs: build");
  assert.deepEqual(workflowIssues("ci.yml", single), []);
  const unneeded = WORKFLOW.replace("    needs: [build]\n", "");
  assert.deepEqual(messages(workflowIssues("ci.yml", unneeded)), [
    "gate must need build",
  ]);
  const lenient = WORKFLOW.replace(
    " || contains(needs.*.result, 'skipped')",
    "",
  );
  assert.deepEqual(messages(workflowIssues("ci.yml", lenient)), [
    "gate must fail on skipped",
  ]);
  assert.deepEqual(jobBlocks("name: none\n"), []);
});

test("composite downloads verify a digest or commit in the same step", () => {
  const unhashed = ACTION.replace(/\s+if \(\(Get-FileHash[^\n]*/, "");
  assert.deepEqual(messages(actionIssues("action.yml", unhashed)), [
    "download without digest check",
  ]);
  const unchecked = ACTION.replace(/\s+if \(\(git -C repo rev-parse[^\n]*/, "");
  assert.deepEqual(messages(actionIssues("action.yml", unchecked)), [
    "git fetch without commit check",
  ]);
});

test("step blocks stop at malformed or dedented content", () => {
  assert.deepEqual(stepBlocks("steps:\n    stray: value\n  - run: a\n"), []);
  assert.deepEqual(
    stepBlocks("steps:\n  - run: a\n    shell: bash\nnext: 1\n").map(
      (block) => block.text,
    ),
    ["  - run: a\n    shell: bash"],
  );
});

test("a check report counts only for the trusted manifest, fresh and current", () => {
  const notBefore = Date.parse("2026-12-01T10:00:00Z");
  const required = ["Lint", "Docs"];
  const valid = {
    result: "PASS",
    steps: [
      { name: "Lint", ok: true },
      { name: "Docs", ok: true },
    ],
    evidence: "fresh",
    generatedAt: "2026-12-01T10:05:00Z",
  };
  assert.deepEqual(reportIssues(valid, { notBefore, required }), []);
  assert.deepEqual(reportIssues(null, { notBefore, required }), [
    "report is missing",
  ]);
  assert.deepEqual(
    reportIssues(
      {
        result: "FAIL",
        required: ["Lint"],
        steps: [{ name: "Lint", ok: false }],
        evidence: "cached",
        generatedAt: "2026-12-01T09:00:00Z",
      },
      { notBefore, required },
    ),
    [
      "result is FAIL",
      "Lint: failed",
      "Docs: did not run",
      "evidence is not fresh",
      "report predates this job",
    ],
  );
  assert.deepEqual(
    reportIssues(
      { result: "PASS", evidence: "fresh" },
      { notBefore, required: [] },
    ),
    ["report predates this job"],
  );
  assert.ok(REQUIRED_CHECKS.includes("CI workflows"));
});
