class_name PugoTheme
extends RefCounted

## The game's one style home (the Godot counterpart of apps/web globals.css):
## a Theme built from PugoPalette plus the few control factories every screen
## uses, so sizes, radii and colors live here and nowhere else. Soft matte
## miniature-toy chrome (AME-01): rounded panels, a sinking pressed state,
## 48 px touch targets (UX-001), focus visible without color alone.
##
## See also: /docs/concepts/ux.md, /game/src/presentation/theme/pugo_palette.gd

const FONT_SIZE := 18
const TITLE_SIZE := 40
const HEADING_SIZE := 24
const TARGET := 48.0
const RADIUS := 14
const GAP := 12
const PAD := 16
const PAGE_MARGIN_COMPACT := 12
const PAGE_MARGIN_WIDE := 32
## Shortest window side below which layouts use compact spacing.
const COMPACT_BELOW := 600.0

static var _theme: Theme


static func theme() -> Theme:
	if _theme == null:
		_theme = _build()
	return _theme


static func button(text: String, primary: bool = false) -> Button:
	var control := Button.new()
	control.text = text
	control.custom_minimum_size = Vector2(TARGET * 2.0, TARGET)
	control.focus_mode = Control.FOCUS_ALL
	if primary:
		control.theme_type_variation = &"PrimaryButton"
	return control


static func label(text: String, size: int = FONT_SIZE, muted: bool = false) -> Label:
	var control := Label.new()
	control.text = text
	control.add_theme_font_size_override("font_size", size)
	control.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	if muted:
		control.theme_type_variation = &"MutedLabel"
	return control


## The page inset every full screen keeps from the window edge: compact on
## small screens (the short-landscape phone included), roomier on large ones.
static func page() -> PugoPage:
	return PugoPage.new()


static func page_margin(area: Vector2) -> int:
	return PAGE_MARGIN_COMPACT if minf(area.x, area.y) < COMPACT_BELOW else PAGE_MARGIN_WIDE


static func fit_page(page_container: MarginContainer, area: Vector2) -> void:
	var margin := page_margin(area)
	for side: String in ["margin_left", "margin_right", "margin_top", "margin_bottom"]:
		page_container.add_theme_constant_override(side, margin)


static func panel() -> PanelContainer:
	return PanelContainer.new()


static func row() -> HBoxContainer:
	var box := HBoxContainer.new()
	box.add_theme_constant_override("separation", GAP)
	return box


static func column() -> VBoxContainer:
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", GAP)
	return box


static func _box(fill: Color, border: Color, sink: float = 0.0) -> StyleBoxFlat:
	var box := StyleBoxFlat.new()
	box.bg_color = fill
	box.border_color = border
	box.set_border_width_all(2)
	box.set_corner_radius_all(RADIUS)
	box.content_margin_left = PAD
	box.content_margin_right = PAD
	box.content_margin_top = 8.0 + sink
	box.content_margin_bottom = 8.0 - sink
	box.shadow_color = PugoPalette.CUT
	box.shadow_size = 0 if sink > 0.0 else 3
	box.shadow_offset = Vector2(0, 3)
	return box


static func _build() -> Theme:
	var built := Theme.new()
	built.default_font_size = FONT_SIZE
	built.set_color("font_color", "Label", PugoPalette.INK)
	built.set_type_variation(&"MutedLabel", &"Label")
	built.set_color("font_color", "MutedLabel", PugoPalette.INK_MUTED)
	for state: String in ["normal", "hover", "pressed", "focus", "disabled"]:
		built.set_stylebox(state, "Button", _button_box(state, PugoPalette.PAPER))
	built.set_type_variation(&"PrimaryButton", &"Button")
	for state: String in ["normal", "hover", "pressed", "focus", "disabled"]:
		built.set_stylebox(state, "PrimaryButton", _button_box(state, PugoPalette.MECHANISM))
	for name: String in [
		"font_color", "font_hover_color", "font_pressed_color", "font_focus_color"
	]:
		built.set_color(name, "Button", PugoPalette.INK)
	built.set_color("font_disabled_color", "Button", PugoPalette.INK_MUTED)
	built.set_stylebox("panel", "PanelContainer", _box(PugoPalette.PAPER, PugoPalette.CUT))
	built.set_stylebox("panel", "PopupPanel", _box(PugoPalette.PAPER, PugoPalette.INK))
	built.set_stylebox("normal", "LineEdit", _box(PugoPalette.PAPER, PugoPalette.INK_MUTED))
	built.set_stylebox("focus", "LineEdit", _box(PugoPalette.PAPER, PugoPalette.INK))
	built.set_color("font_color", "LineEdit", PugoPalette.INK)
	return built


static func _button_box(state: String, fill: Color) -> StyleBoxFlat:
	match state:
		"hover":
			return _box(fill.lightened(0.08), PugoPalette.INK)
		"pressed":
			return _box(fill.darkened(0.06), PugoPalette.INK, 3.0)
		"focus":
			var focus := _box(fill, PugoPalette.INK)
			focus.draw_center = false
			focus.set_border_width_all(4)
			return focus
		"disabled":
			return _box(PugoPalette.CANVAS, PugoPalette.CUT)
	return _box(fill, PugoPalette.INK)
