# @pugo/core

The portable deterministic C++20 core, built for native targets and WebAssembly from one source.

- Layout, rules and tasks: [docs/reference/core.md](../docs/reference/core.md)
- Pinned toolchain and install commands: [docs/architecture/decisions/0001-toolchain.md](../docs/architecture/decisions/0001-toolchain.md)

```bash
pnpm --filter @pugo/core test           # native + Wasm suites and digest parity
pnpm --filter @pugo/core test:coverage  # 100% per-file coverage gate
```
