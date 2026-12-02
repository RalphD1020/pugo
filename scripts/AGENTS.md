# scripts/ — local rules (repository harness)

Root rules apply ([AGENTS.md](../AGENTS.md)). Reference: [tooling](../docs/reference/tooling.md), [engineering standards](../docs/reference/engineering.md).

- The harness is first-party software: it has tests in `test:tooling`, including deliberately broken fixtures that must fail.
- A mandatory check never passes silently: a missing tool, a failed subprocess, zero discovered tests, an unmeasured file, a timeout or a skipped required step exits nonzero (ENG-HARNESS-001). Print one machine-readable `PUGO_RESULT {…}` line per runner.
- Checks never mutate sources; formatters run only from explicit `format` commands. Reports name the step, requirement IDs, reproduction command and evidence path, bound to the tested revision.
- Never hardcode machine paths; resolve tools through the existing resolvers (`scripts/godot-bin.mjs`, `core/scripts/toolchain.mjs`) and fail closed on version mismatch without downloading anything (ENG-TOOLCHAIN-001).
- Hooks and CI call these same scripts; never re-implement a check inside a hook or workflow.
