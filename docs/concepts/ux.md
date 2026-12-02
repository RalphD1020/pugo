# UX and visual language

See also: [web](./web.md), [game concept index](./game.md), [assets](../reference/assets.md), [invariants](../../spec/invariants.md#ux-001)

Pugo feels like touching well-made little toys on a desk: calm, tactile, readable. Quiet chrome stays separate from the machine. Nothing flashes, shakes or nags.

## Game art direction

The game world is a soft, matte, origami-inspired miniature-toy world, organized by Living Knolling. A Monster's Expedition is the primary reference for art, feel, sound, pacing and calm running simulations; Opus Magnum is the secondary reference for open-ended machine design. Pugo uses its own original assets, layouts and sounds.

- Rounded silhouettes, matte materials, clean solid colors, restrained shading and soft contact shadows on generous negative space. Origami contributes form (purposeful folds, simplified facets), not paper texture; paper is an optional decorative finish, not the required look.
- Cosmetic depth, bevels and shadows never move contact edges, ports or collision geometry. The simulation stays exact; presentation only describes it.
- Teal is reserved for padded contact surfaces in the game world. It never signals success, connection or power.
- Feedback describes real committed facts: a Part fits, a Component is built, power is connected, a Device works. The biggest moment is a Device coming alive.
- Only the mascot, Egg and Marble use authored artwork ([assets](../reference/assets.md)). Everything else is procedural Godot geometry.

## Living Knolling

Pugo looks like knolling artwork when stopped, kinetic art when running and a collection of well-designed objects as desktop widgets. Four pillars each govern one aspect: knolling organizes Parts, Components, Devices and interfaces (alignment, grouping, spacing, negative space, contextual UI); origami shapes individual objects (matte surfaces, simplified geometry, purposeful folds); A Monster's Expedition governs interaction and discovery; kinetic sculpture governs the running machine.

- The grid is a workbench: subtle when idle, contextual while placing, replacing or connecting, faded while running, hidden in widgets. Fading never changes the logical grid. Its 36 mm macro cells are about one and a half egg widths, with 3 mm fine cells for precise work; zooming out emphasizes Devices and macro cells, zooming in reveals Components, fine cells and connections.
- An optional Gravity Ruler turns the grid into a measuring instrument: from a release point it shows when a falling object arrives, how fast and with how much work, using the same physics as the simulation and the actual snapped position. Equal times are not equal distances, so its marks are spaced unevenly.
- Anchors align to the grid; functional geometry keeps its function (a ramp stays inclined). Visual spacing is a tool for the player, never a mechanical rule.
- The catalog is a drawer of the same objects the player places, grouped by what they do, in a stable order. It has two views over the same items: the Device library ("what do I want to accomplish?", the beginner default) and the mechanical toolbox ("how do I make it happen?").
- Devices stay visible as their mechanisms. A Part has no border, a Component a fine open border, a Device a stronger one; both leave openings where other machines connect and never cover gears, payloads or controls. The default view emphasizes whole Devices; zooming or inspecting reveals the mechanisms inside without changing anything.
- Connections use three physical actions: **Turn** (red, rotating), **Push / Pull** (blue, linear) and **Pass** (green, eggs and marbles passing through), with structural attachment handled automatically in neutral gray. Each color comes with a motion symbol. Picking something up highlights compatible edges nearby; it snaps magnetically, and once connected the colored edges and the seam between the pieces disappear. Colors appear only while editing.
- Viewing and editing are separate: Devices can be operated while viewing a running Project; editing works on a running or paused Project without pausing it, and operating a Device never opens the editor ([LIVE-001](../../spec/invariants.md#live-001)).
- One camera serves the full game, small windows and phones: free, follow the egg, lock to a mechanism (such as a clock face) or lock to an area, plus Fit Workshop and named saved Views. A future desktop widget is the same game in a window of at most a quarter of the screen area.
- Passive watching stays calm: no grids, connection colors or reward effects while viewing; the moving machine is the feedback. Coming back after a while opens the Workshop as it is now, with an optional quiet summary.
- Selecting a Device shows its available improvements with their effect in plain language, the Parts and space they need, and their price. Bringing a Device near a compatible interface previews the connection, says what it will do, and suggests an adapter when the motion does not match.
- Grid fading, catalog layout, selection, inspection views, transitions and group names never change the simulation. Placement, resizing, moving and material changes reach it only when committed through the same validation as any edit.
- Knolling organizes the application, never the player's creations. Any machine the mechanical rules allow is welcome: compact, sprawling, asymmetric, inefficient or purposeless. Organization tools are optional and only run when the player asks. There are no tidiness scores, symmetry rules or aesthetic penalties.
- Basic conveniences (multi-select, align, distribute, camera) are never locked behind progression. Tidy works on a selection, a neighborhood or the whole Workshop; it keeps every required connection, pin and moving clearance, and says so when a move would change how a machine behaves.
- When goals conflict: physical truth, then accessibility, then responsiveness, then organization, then beauty, then decoration. Organization and beauty decide presentation only.

## Palette (UX-001)

One palette, two homes: `PugoPalette` (`game/src/presentation/theme/pugo_palette.gd`) and the `@theme` tokens in `apps/web/src/app/globals.css`. `apps/web/src/app/theme.test.ts` holds the two together and proves contrast.

| Token      | Value                   | Use                                                            |
| ---------- | ----------------------- | -------------------------------------------------------------- |
| Canvas     | `#F6F1E4` eggshell      | page and board background                                      |
| Paper      | `#FFFCF5`               | cards, header, panels                                          |
| Cut        | `#E4D7BB`               | the offset "cut" beneath paper cards (decorative only)         |
| Ink        | `#343A37` charcoal      | text, edges, focus ring, button press shadow                   |
| Ink muted  | `#5B605B`               | secondary text (≥ 4.5:1 on canvas and paper)                   |
| Mechanism  | `#CE9949` golden orange | primary actions, mechanism fills (always with an ink edge)     |
| Protection | `#39777D` teal          | game: padded surfaces only; site: links, "Coming later" badges |

Text reaches 4.5:1 and essential boundaries 3:1. Color never carries meaning alone: valid, invalid, compatible and predicted states also get a shape, icon or label.

## Website chrome

The website gateway uses an interim paper styling built on the shared palette. It frames the game and does not define the game's art.

- Die-cut paper: 2 px charcoal edges, 12 px panel radius, 10 px control radius, and a solid offset "cut" shadow. No gradients, blur shadows, metal, texture or steampunk clutter.
- Buttons are paper that presses down: an ink offset shadow that collapses with a 3 px translate on press (120 ms ease-out). Reduced motion removes the transition, not the state change.
- Spacing is a 4/8 px scale. System sans, regular to semibold weights, tabular numerals for numbers, 16 px body. Titles in sentence case; no all-caps tracking.
- Primary touch targets are at least 44×44 CSS px. Design starts at a 360 px portrait phone and reflows at 320 px; the UI is never scaled down as a whole.

## Navigation and copy

- Header: Pugo wordmark (with the mascot), then a few plain links and one primary action.
- Discord and Patreon appear as secondary text stubs, disabled with "Coming later" until a real URL is configured (WEB-006). No fake links.
- Plain language, no engineering jargon. Use Device, piece, Toolkit; never Invention.
- System Messages (instructions, diagnostics, recognition, hints) are the game's sincere voice: accurate, kind and never sarcastic toward the player. Pugo is the only character and supplies the comedy ([NARRATIVE-001](../../spec/invariants.md#narrative-001)).
- Guests can play immediately; no login before play.
- Every project screen shows the workshop's Eggbucks balance in the top-right of its header, updated in place. Earnings never trigger a sound, notification or particle per operation; only milestones get a subtle celebration ([ECON-001](../../spec/invariants.md#econ-001)).
- One accomplishment gets one coherent moment: the machine moves, the objective ticks, and Pugo may react once. Routine work gets no avatar reaction, unlocked achievements are announced once (grouped when several arrive together), and nothing flashes, shakes or blocks control. Presentation settings (motion, Quiet mode, show Pugo) never change the simulation ([AVATAR-001](../../spec/invariants.md#avatar-001)).
- A reserve says what it needs: "Waiting for power", "Holding work" or "Fully wound". Parts that need no reserve show none.
- Failures are explained calmly and specifically, with a next step, and never blame the player. A save that failed is always reported; it is never presented as saved ([PROD-001](../../spec/invariants.md#prod-001)).

## Motion and sound

Feedback follows real committed events only: one confirmation per commit, a short halo on snap, a calm localized reason on failure. No confetti, screen shake or looping hover effects. The player's own action gets crisp tactile priority; routine automatic operation is quieter. Sound is soft wood, felt, cork and muted metal, restrained and optional; silence is valid.
