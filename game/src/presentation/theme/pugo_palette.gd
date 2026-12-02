class_name PugoPalette
extends RefCounted

## Palette shared by the game and the website
## (`apps/web/src/app/globals.css`, held in step by `theme.test.ts`).
## Eggshell canvas, golden-orange mechanisms, teal for padded surfaces only,
## charcoal ink edges. Color never carries meaning alone.
##
## See also: /docs/concepts/ux.md

const CANVAS := Color("#f6f1e4")
const PAPER := Color("#fffcf5")
const CUT := Color("#e4d7bb")
const INK := Color("#343a37")
const INK_MUTED := Color("#5b605b")
const MECHANISM := Color("#ce9949")
const PROTECTION := Color("#39777d")
## Prototype reference swatches (UX §3.5): warm amber marks commissioning and
## work, never a material; soft steel for metal bodies.
const COMMISSION := Color("#f5d488")
const STEEL := Color("#a6ada9")
