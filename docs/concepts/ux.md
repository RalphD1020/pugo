# UX and visual language

See also: [web](./web.md), [game concept index](./game.md), [assets](../reference/assets.md), [invariants](../../spec/invariants.md#ux-001)

Pugo feels like touching well-made little toys on a desk: calm, tactile, readable. Quiet chrome stays separate from the machine. Nothing flashes, shakes or nags.

## Game art direction

The game world is a soft, stylized miniature-toy world. A Monster's Expedition is the primary reference for art, feel, sound, pacing and calm running simulations; Opus Magnum is the secondary reference for open-ended machine design. Pugo uses its own original assets, layouts and sounds.

- Rounded silhouettes, matte materials, clean solid colors, restrained shading and soft contact shadows on generous negative space. Paper is an optional decorative finish, not the required look.
- Cosmetic depth, bevels and shadows never move contact edges, ports or collision geometry. The simulation stays exact; presentation only describes it.
- Teal is reserved for padded contact surfaces in the game world. It never signals success, connection or power.
- Feedback describes real committed facts: a Part fits, a Component is built, power is connected, a Device works. The biggest moment is a Device coming alive.
- Only the mascot, Egg and Marble use authored artwork ([assets](../reference/assets.md)). Everything else is procedural Godot geometry.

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
- Guests can play immediately; no login before play.

## Motion and sound

Feedback follows real committed events only: one confirmation per commit, a short halo on snap, a calm localized reason on failure. No confetti, screen shake or looping hover effects. The player's own action gets crisp tactile priority; routine automatic operation is quieter. Sound is soft wood, felt, cork and muted metal, restrained and optional; silence is valid.
