# game/native/ — local rules

Root rules apply ([AGENTS.md](../../AGENTS.md)). Reference: [Godot conventions](../../docs/reference/godot.md#native-bridge), [engineering standards](../../docs/reference/engineering.md).

- The bridge follows godot-cpp conventions: registered methods are Godot API (`snake_case`) and are never renamed for style. Calls into the core use the core's Google names.
- Validate and convert only: range-check every Variant, refuse unknown kinds, ports and edits at the boundary, translate typed results consistently. No physics, energy, economy or progression logic here (BRIDGE-001).
- No exception crosses the GDExtension ABI (PROD-001). Respect Godot object lifetimes and thread restrictions.
- Batch reads: one packed array per stream per frame; never expose mutable canonical memory.
- `godot-cpp/` is vendored and pinned: never edit, reformat or rename it; it is included as a system header so its warnings stay its own.
