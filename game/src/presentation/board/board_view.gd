class_name BoardView
extends Control

## Read-only projection of one Project and its run: the toy shelf with Pugo,
## the floor line, procedural miniature-toy parts, payloads and spills
## (PRES-001: presentation never decides outcomes). Pointer input becomes
## intents (tap a part, tap empty space, drag a part) for the screen to turn
## into commands. Only mouse events are handled: Godot emulates the mouse
## from touch, so one tap never activates twice.
##
## See also: /docs/concepts/ux.md, /game/src/app/play_screen.gd

signal part_tapped(part_id: int)
signal empty_tapped(cell: Vector2i)
signal part_dropped(part_id: int, cell: Vector2i)
## A completed downward turn of a counter's side knob (a live reset actuation).
signal knob_turned(part_id: int)

## Space above the ledge for the shelf and Pugo, in fine cells.
const SHELF_CELLS := 22.0
const MARGIN_CELLS := 4.0
## Placement snaps to half macro cells.
const SNAP := 6
const DRAG_THRESHOLD := 8.0
## Housing perimeter inset and the width of one integration opening, in cells.
const HOUSING_INSET := 1.0
const OPENING_CELLS := 3.0
## Presentation stroke for an instantaneous press, in simulation ticks: the
## committed press shows as a short, restrained response, never a longer one.
const PRESS_TICKS := 6
const SETTLE_SECONDS := 0.3
## Minimum screen-space hit size for any control (UX-001), independent of the
## part's physical footprint.
const MIN_HIT := 48.0
## The tally counter's side knob: center and radius in cells relative to the
## counter's anchor, and the downward drag (in cells) that reaches the detent.
const KNOB_CENTER := Vector2(20.5, 6.0)
const KNOB_RADIUS := 2.6
const KNOB_DRAG_CELLS := 8.0

var described: Dictionary = {}
var bodies := PackedFloat64Array()
var part_states: Dictionary = {}
var spills := PackedFloat64Array()
var selected := 0
var editing := false
## {rects: PackedInt32Array, x: int, y: int, valid: bool} or empty.
var ghost: Dictionary = {}
## Pugo on the shelf (presentation only; driven by PresentationDirector cues).
var pugo := PugoPresenter.new()

var _scale := 1.0
var _origin := Vector2.ZERO
var _press := Vector2.ZERO
var _pressed_part := 0
var _dragging := false
## Part id -> housing segments (pairs of cell points relative to the part),
## rebuilt only when the construction changes.
var _housing: Dictionary = {}
## Part id -> settle amount (1 → 0) while a new housing settles into place.
var _settle: Dictionary = {}
var _styles: Dictionary = {}
## The counter whose knob is being turned, and how far (0 → 1 at the detent).
var _knob_part := 0
var _knob_turn := 0.0


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_STOP
	focus_mode = Control.FOCUS_ALL
	add_child(pugo)
	resized.connect(_relayout)


## Board size in fine cells (width, height) for a described Project.
static func board_cells(project: Dictionary) -> Vector2:
	return (
		Vector2(int(project.get("board_width", 8)), int(project.get("board_height", 8)))
		* PugoIds.FINE_PER_MACRO
	)


## The Fit of the board plus shelf in `area`.
static func fit(cells: Vector2, area: Vector2) -> Fit:
	var total := Vector2(cells.x + 2.0 * MARGIN_CELLS, cells.y + SHELF_CELLS + MARGIN_CELLS)
	var per_cell := minf(area.x / total.x, area.y / total.y)
	var used := total * per_cell
	var corner := (area - used) * 0.5
	return Fit.new(per_cell, corner + Vector2(MARGIN_CELLS, SHELF_CELLS + cells.y) * per_cell)


## Fine-cell coordinates (y up) of a local pixel position.
func cell_at(local: Vector2) -> Vector2:
	return Vector2(local.x - _origin.x, _origin.y - local.y) / _scale


func to_pixels(cell: Vector2) -> Vector2:
	return _origin + Vector2(cell.x, -cell.y) * _scale


## Shows a construction. With `settle_new`, housings that just appeared (a
## Component placed by an edit) settle into place; loading never animates.
func show_project(project: Dictionary, settle_new: bool = false) -> void:
	var previous := _housing
	described = project
	_housing = {}
	for part: Dictionary in _parts():
		if bool(part.get("housed", false)):
			var id := int(part["id"])
			_housing[id] = housing_segments(
				Vector2(int(part["w"]), int(part["h"])), part["openings"]
			)
			if settle_new and not previous.has(id):
				_start_settle(id)
	_relayout()


func has_housing(part_id: int) -> bool:
	return _housing.has(part_id)


func is_settling() -> bool:
	return not _settle.is_empty()


func _start_settle(part_id: int) -> void:
	_settle[part_id] = 1.0
	var tween := create_tween()
	tween.tween_method(
		func(amount: float) -> void:
			_settle[part_id] = amount
			queue_redraw(),
		1.0,
		0.0,
		SETTLE_SECONDS
	)
	tween.finished.connect(func() -> void: _settle.erase(part_id))


## Open-faced housing perimeter for a footprint of `cells` (w, h): an inset
## rounded border with one gap per integration point, centered and spread
## evenly along its edge. `openings` is [port, side, ...] from the core.
static func housing_segments(
	cells: Vector2, openings: PackedInt32Array
) -> Array[PackedVector2Array]:
	var low := Vector2(HOUSING_INSET, HOUSING_INSET)
	var high := cells - low
	var corners := [
		Vector2(low.x, high.y),
		Vector2(low.x, low.y),
		Vector2(high.x, high.y),
		Vector2(high.x, low.y)
	]
	# Edges in the core's PortSide order (left, right, bottom, top), corner to corner.
	var edges := [
		[corners[0], corners[1]],
		[corners[2], corners[3]],
		[corners[1], corners[3]],
		[corners[0], corners[2]]
	]
	var counts: Array[int] = [0, 0, 0, 0]
	for base: int in range(0, openings.size(), 2):
		counts[openings[base + 1]] += 1
	var segments: Array[PackedVector2Array] = []
	for side: int in 4:
		var start: Vector2 = edges[side][0]
		var end: Vector2 = edges[side][1]
		var length := start.distance_to(end)
		var cursor := 0.0
		for slot: int in counts[side]:
			var center := length * float(slot + 1) / float(counts[side] + 1)
			var gap_start := maxf(cursor, center - OPENING_CELLS * 0.5)
			segments.append(
				PackedVector2Array(
					[start.lerp(end, cursor / length), start.lerp(end, gap_start / length)]
				)
			)
			cursor = minf(length, center + OPENING_CELLS * 0.5)
		segments.append(PackedVector2Array([start.lerp(end, cursor / length), end]))
	return segments


## How far a counter's ratchet is from ready (1 just indexed → 0 rearmed),
## straight from the canonical rearm ticks.
static func rearm_fraction(state: PackedInt64Array) -> float:
	if state.size() <= PugoIds.PART_REARM:
		return 0.0
	return clampf(float(state[PugoIds.PART_REARM]) / PugoIds.INDEX_TICKS, 0.0, 1.0)


## Depth of a button's press stroke (1 at the committed press → 0 after
## PRESS_TICKS simulation ticks; 0 if it never operated).
static func press_depth(state: PackedInt64Array) -> float:
	if state.size() <= PugoIds.PART_SINCE or state[PugoIds.PART_SINCE] < 0:
		return 0.0
	return clampf(1.0 - float(state[PugoIds.PART_SINCE]) / PRESS_TICKS, 0.0, 1.0)


func show_state(
	body_data: PackedFloat64Array, part_data: PackedInt64Array, spill_data: PackedFloat64Array
) -> void:
	bodies = body_data
	spills = spill_data
	part_states.clear()
	for base: int in range(0, part_data.size(), PugoIds.PART_STRIDE):
		part_states[int(part_data[base])] = part_data.slice(base, base + PugoIds.PART_STRIDE)
	queue_redraw()


## Plays a PresentationDirector cue on Pugo (presentation only).
func react(cue: StringName) -> void:
	pugo.perform(cue)


## The top-most part whose footprint covers `cell`, or 0. Small parts get a
## larger tap region (at least MIN_HIT screen units) without any change to
## their physical footprint.
func part_at(cell: Vector2) -> int:
	for part: Dictionary in _parts():
		var rects: PackedInt32Array = part["rects"]
		for base: int in range(0, rects.size(), 4):
			var rect := Rect2(
				int(part["x"]) + rects[base],
				int(part["y"]) + rects[base + 1],
				rects[base + 2],
				rects[base + 3]
			)
			if rect.grow(hit_margin(rect.size, _scale)).has_point(cell):
				return int(part["id"])
	return 0


## Cells to grow a rectangle of `cells` so its smaller side spans MIN_HIT
## screen units at `scale` (never less than one cell).
static func hit_margin(cells: Vector2, scale_px: float) -> float:
	if scale_px <= 0.0:
		return 1.0
	return maxf(1.0, (MIN_HIT / scale_px - minf(cells.x, cells.y)) * 0.5)


## The counter whose side knob is under `cell`, or 0.
func knob_at(cell: Vector2) -> int:
	var reach := maxf(KNOB_RADIUS, MIN_HIT * 0.5 / maxf(_scale, 0.001))
	for part: Dictionary in _parts():
		if int(part["kind"]) == PugoIds.KIND_COUNTER:
			var center := Vector2(int(part["x"]), int(part["y"])) + KNOB_CENTER
			if center.distance_to(cell) <= reach:
				return int(part["id"])
	return 0


## How far a downward drag of `pixels` turns the knob toward its detent.
static func knob_turn(pixels: float, scale_px: float) -> float:
	return clampf(pixels / maxf(KNOB_DRAG_CELLS * scale_px, 0.001), 0.0, 1.0)


func part_info(part_id: int) -> Dictionary:
	for entry: Dictionary in _parts():
		if int(entry["id"]) == part_id:
			return entry
	return {}


static func snap_cell(cell: Vector2) -> Vector2i:
	return Vector2i(int(floor(cell.x / SNAP)) * SNAP, int(floor(cell.y / SNAP)) * SNAP)


func _gui_input(event: InputEvent) -> void:
	var button := event as InputEventMouseButton
	if button != null and button.button_index == MOUSE_BUTTON_LEFT:
		if button.pressed:
			_press = button.position
			_knob_part = 0 if editing else knob_at(cell_at(button.position))
			_knob_turn = 0.0
			_pressed_part = 0 if _knob_part != 0 else part_at(cell_at(button.position))
			_dragging = false
			grab_focus()
		else:
			_release(button.position)
		accept_event()
		return
	var motion := event as InputEventMouseMotion
	if motion != null and _knob_part != 0:
		_knob_turn = knob_turn(motion.position.y - _press.y, _scale)
		queue_redraw()
		return
	if (
		motion != null
		and _pressed_part != 0
		and editing
		and motion.position.distance_to(_press) > DRAG_THRESHOLD
	):
		_dragging = true
		var dragged := part_info(_pressed_part)
		ghost = {
			"rects": dragged["rects"],
			"x": snap_cell(cell_at(motion.position)).x,
			"y": snap_cell(cell_at(motion.position)).y,
			"valid": true
		}
		queue_redraw()


func _release(at: Vector2) -> void:
	if _knob_part != 0:
		# Past the detent the mechanism takes over; short of it the knob springs back.
		if _knob_turn >= 1.0:
			knob_turned.emit(_knob_part)
		_knob_part = 0
		_knob_turn = 0.0
		queue_redraw()
		return
	var cell := cell_at(at)
	if _dragging:
		part_dropped.emit(_pressed_part, snap_cell(cell))
	elif _pressed_part != 0:
		part_tapped.emit(_pressed_part)
	else:
		empty_tapped.emit(snap_cell(cell))
	_dragging = false
	_pressed_part = 0
	ghost = {}
	queue_redraw()


func _relayout() -> void:
	var fitted := fit(board_cells(described), size)
	_scale = fitted.scale
	_origin = fitted.origin
	for entry: Dictionary in _parts():
		if int(entry["kind"]) == PugoIds.KIND_DROPPER:
			pugo.place(
				to_pixels(Vector2(int(entry["x"]) + 6, int(described["ledge"]) + 3)), _scale * 18.0
			)
	queue_redraw()


func _parts() -> Array:
	return described.get("parts", [])


func _draw() -> void:
	# Nothing to draw before a Project arrives or while laid out at zero size.
	if described.is_empty() or _scale <= 0.0:
		return
	var cells := board_cells(described)
	var ledge := float(described["ledge"])
	var floor_y := float(described["floor"])
	# Board, then the shelf along the ledge and the floor line at the catcher.
	draw_rect(
		Rect2(to_pixels(Vector2(0, ledge)), Vector2(cells.x, ledge - floor_y) * _scale),
		PugoPalette.PAPER
	)
	var shelf := Rect2(to_pixels(Vector2(-2, ledge + 2)), Vector2(cells.x + 4, 2) * _scale)
	draw_style_box(_rounded(PugoPalette.MECHANISM.darkened(0.25), _scale), shelf)
	draw_dashed_line(
		to_pixels(Vector2(0, floor_y)),
		to_pixels(Vector2(cells.x, floor_y)),
		PugoPalette.INK_MUTED,
		maxf(1.0, _scale * 0.5),
		_scale * 3.0
	)
	if editing:
		_draw_grid(cells, ledge, floor_y)
	for entry: Dictionary in _parts():
		_draw_part(entry)
	_draw_spills()
	_draw_bodies()
	if not ghost.is_empty():
		_draw_ghost()


func _draw_grid(cells: Vector2, ledge: float, floor_y: float) -> void:
	var line := Color(PugoPalette.CUT, 0.6)
	for x: int in range(0, int(cells.x) + 1, PugoIds.FINE_PER_MACRO):
		draw_line(to_pixels(Vector2(x, floor_y)), to_pixels(Vector2(x, ledge)), line, 1.0)
	for y: int in range(int(floor_y), int(ledge) + 1, PugoIds.FINE_PER_MACRO):
		draw_line(to_pixels(Vector2(0, y)), to_pixels(Vector2(cells.x, y)), line, 1.0)


func _draw_part(entry: Dictionary) -> void:
	var kind := int(entry["kind"])
	var origin := Vector2(int(entry["x"]), int(entry["y"]))
	var size_cells := Vector2(int(entry["w"]), int(entry["h"]))
	var params: Dictionary = entry["params"]
	var state: PackedInt64Array = part_states.get(int(entry["id"]), PackedInt64Array())
	var value := int(state[PugoIds.PART_VALUE]) if state.size() > 0 else 0
	var status := int(state[PugoIds.PART_STATUS]) if state.size() > 0 else PugoIds.STATUS_BUILT
	var box := Rect2(to_pixels(origin + Vector2(0, size_cells.y)), size_cells * _scale)
	var surface := (
		PugoPalette.PROTECTION if bool(params.get("padded", false)) else PugoPalette.MECHANISM
	)
	match kind:
		PugoIds.KIND_RAMP:
			var run := int(params["length"]) * PugoIds.FINE_PER_MACRO
			var high := origin.y + int(params["length"]) * int(params["drop"]) + 0.5
			var low := origin.y + 0.5
			var start := Vector2(origin.x, low if bool(params["mirrored"]) else high)
			var end := Vector2(origin.x + run, high if bool(params["mirrored"]) else low)
			_thick(start, end, surface)
		PugoIds.KIND_CATCHER:
			var left := origin.x + 0.5
			var right := origin.x + 23.5
			_thick(Vector2(left, origin.y + 0.5), Vector2(right, origin.y + 0.5), surface)
			_thick(Vector2(left, origin.y + 0.5), Vector2(left, origin.y + 12), surface)
			_thick(Vector2(right, origin.y + 0.5), Vector2(right, origin.y + 12), surface)
		PugoIds.KIND_BUTTON:
			var depth := press_depth(state)
			var cap := box.size.x * (0.38 - 0.06 * depth)
			draw_circle(
				box.get_center() + Vector2(0, _scale * depth), cap, surface.darkened(0.12 * depth)
			)
			draw_arc(
				box.get_center() + Vector2(0, _scale * depth),
				cap,
				0.0,
				TAU,
				32,
				PugoPalette.INK,
				maxf(1.0, _scale * 0.6)
			)
		PugoIds.KIND_COUNTER, PugoIds.KIND_DISPLAY:
			var face := (
				PugoPalette.INK
				if kind == PugoIds.KIND_DISPLAY
				else (
					PugoPalette.PROTECTION.lightened(0.6)
					if bool(params.get("padded", false))
					else PugoPalette.PAPER
				)
			)
			draw_style_box(_rounded(face, _scale * 2.0), box)
			var ink := PugoPalette.INK if kind == PugoIds.KIND_COUNTER else PugoPalette.PAPER
			if kind == PugoIds.KIND_COUNTER:
				_draw_ratchet(box, value, rearm_fraction(state))
				_draw_tally_controls(int(entry["id"]), origin, state)
			var font := ThemeDB.fallback_font
			var text_size := int(box.size.y * 0.5)
			var digits := (
				Rect2(
					box.position + Vector2(box.size.x * 0.3, 0),
					Vector2(box.size.x * 0.45, box.size.y)
				)
				if kind == PugoIds.KIND_COUNTER
				else box
			)
			if text_size >= 1:
				draw_string(
					font,
					digits.position + Vector2(0, box.size.y * 0.7),
					str(value),
					HORIZONTAL_ALIGNMENT_CENTER,
					digits.size.x,
					text_size,
					ink
				)
		PugoIds.KIND_RESERVOIR:
			draw_style_box(
				_rounded(
					(
						PugoPalette.PROTECTION.lightened(0.6)
						if bool(params.get("padded", false))
						else PugoPalette.PAPER
					),
					_scale * 2.0
				),
				box
			)
			var fill := clampf(float(value) / 100000.0, 0.0, 1.0)
			var level := Rect2(
				box.position + Vector2(_scale * 2.0, box.size.y * (1.0 - fill)),
				Vector2(box.size.x - _scale * 4.0, box.size.y * fill - _scale * 2.0)
			)
			if fill > 0.0:
				draw_rect(level, PugoPalette.COMMISSION)
		PugoIds.KIND_DROPPER:
			draw_arc(
				box.get_center(),
				box.size.x * 0.45,
				PI * 0.15,
				PI * 0.85,
				16,
				PugoPalette.INK_MUTED,
				maxf(1.0, _scale * 0.5)
			)
	if _housing.has(int(entry["id"])):
		_draw_housing(int(entry["id"]), origin)
	if int(entry["id"]) == selected:
		draw_style_box(_outline(PugoPalette.INK, _scale), box.grow(_scale * 1.5))
	if status & PugoIds.STATUS_ALIVE and kind != PugoIds.KIND_RAMP:
		draw_circle(box.position + Vector2(box.size.x, 0), _scale * 1.6, PugoPalette.COMMISSION)
		draw_arc(
			box.position + Vector2(box.size.x, 0), _scale * 1.6, 0.0, TAU, 16, PugoPalette.INK, 1.0
		)


## The open-faced housing: cached perimeter segments with gaps at the
## integration points. Presentation only; while settling it eases in from
## slightly outside and transparent.
func _draw_housing(part_id: int, origin: Vector2) -> void:
	var settle: float = _settle.get(part_id, 0.0)
	var color := Color(PugoPalette.MECHANISM.darkened(0.3), 1.0 - 0.6 * settle)
	var width := maxf(1.5, _scale * 0.9)
	for segment: PackedVector2Array in _housing[part_id]:
		var start := to_pixels(origin + segment[0])
		var end := to_pixels(origin + segment[1])
		var center := (start + end) * 0.5
		var lift := (center - to_pixels(origin)).normalized() * settle * _scale * 1.5
		draw_line(start + lift, end + lift, color, width)


## The tally counter's controls: a raised top button that dips with each
## committed count, and a grippable side knob. While the player turns it the
## knob follows the finger; once a zeroing stroke runs, its rotation follows
## the canonical zeroing ticks.
func _draw_tally_controls(part_id: int, origin: Vector2, state: PackedInt64Array) -> void:
	var depth := press_depth(state)
	var cap := Rect2(
		to_pixels(origin + Vector2(9.0, 13.6 - depth * 0.8)), Vector2(6.0, 1.6) * _scale
	)
	draw_style_box(_rounded(PugoPalette.MECHANISM, _scale), cap)
	var hub := to_pixels(origin + KNOB_CENTER)
	draw_circle(hub, KNOB_RADIUS * _scale, PugoPalette.MECHANISM.darkened(0.1))
	draw_arc(hub, KNOB_RADIUS * _scale, 0.0, TAU, 24, PugoPalette.INK, maxf(1.0, _scale * 0.4))
	var turn := zeroing_turn(state)
	if part_id == _knob_part:
		turn = _knob_turn
	var pointer := Vector2.from_angle(-PI * 0.5 + turn * TAU) * KNOB_RADIUS * 0.8 * _scale
	draw_line(hub, hub + pointer, PugoPalette.INK, maxf(1.0, _scale * 0.5))


## How far a running zeroing stroke has turned the knob (0 → 1), from the
## canonical remaining zeroing ticks; 0 when no stroke runs.
static func zeroing_turn(state: PackedInt64Array) -> float:
	if state.size() <= PugoIds.PART_ZEROING or state[PugoIds.PART_ZEROING] <= 0:
		return 0.0
	return clampf(1.0 - float(state[PugoIds.PART_ZEROING]) / PugoIds.ZERO_TICKS, 0.0, 1.0)


## A counter's index wheel at its committed position, and the pawl lifted by
## how far the ratchet still is from rearmed.
func _draw_ratchet(box: Rect2, value: int, rearm: float) -> void:
	var hub := box.position + Vector2(box.size.y * 0.55, box.size.y * 0.5)
	var radius := box.size.y * 0.32
	var turn := TAU * float(value % 10) / 10.0
	draw_circle(hub, radius, PugoPalette.MECHANISM.lightened(0.2))
	for tooth: int in 10:
		var angle := turn + TAU * tooth / 10.0
		draw_line(
			hub + Vector2.from_angle(angle) * radius * 0.6,
			hub + Vector2.from_angle(angle) * radius,
			PugoPalette.INK_MUTED,
			maxf(1.0, _scale * 0.3)
		)
	var pawl_base := hub + Vector2(radius * 1.4, -radius)
	var pawl_tip := hub + Vector2.from_angle(-PI * 0.25 - rearm * 0.5) * radius * 1.05
	draw_line(pawl_base, pawl_tip, PugoPalette.INK, maxf(1.0, _scale * 0.5))


func _draw_bodies() -> void:
	var egg := PugoSprites.texture(PugoSprites.EGG)
	for base: int in range(0, bodies.size(), PugoIds.BODY_STRIDE):
		var center := to_pixels(
			Vector2(bodies[base + 2], bodies[base + 3]) / PugoIds.FINE_CELL_METERS
		)
		var angle := -atan2(bodies[base + 5], bodies[base + 4])
		if int(bodies[base + 1]) == PugoIds.ROLE_EGG:
			# The texture's long axis is vertical; the body's is local x.
			var extent := Vector2(8.0, 10.0) * _scale
			draw_set_transform(center, angle + PI * 0.5)
			draw_texture_rect(egg, Rect2(-extent * 0.5, extent), false)
			draw_set_transform(Vector2.ZERO)
		else:
			draw_circle(center, 4.0 * _scale, PugoPalette.STEEL)


func _draw_spills() -> void:
	for base: int in range(0, spills.size(), PugoIds.SPILL_STRIDE):
		var center := to_pixels(
			Vector2(spills[base + 1], spills[base + 2]) / PugoIds.FINE_CELL_METERS
		)
		var fade := clampf(float(spills[base + 5]) / 60.0, 0.0, 1.0)
		draw_circle(
			center + Vector2(0, _scale * 2.0), _scale * 6.0, Color(PugoPalette.PAPER, 0.8 * fade)
		)
		draw_circle(
			center + Vector2(0, _scale * 2.0), _scale * 2.5, Color(PugoPalette.MECHANISM, fade)
		)


func _draw_ghost() -> void:
	var rects: PackedInt32Array = ghost["rects"]
	var tint := (
		Color(PugoPalette.PROTECTION, 0.35)
		if bool(ghost["valid"])
		else Color(PugoPalette.INK, 0.25)
	)
	for base: int in range(0, rects.size(), 4):
		var corner := Vector2(
			int(ghost["x"]) + rects[base], int(ghost["y"]) + rects[base + 1] + rects[base + 3]
		)
		draw_rect(
			Rect2(to_pixels(corner), Vector2(rects[base + 2], rects[base + 3]) * _scale), tint
		)


func _thick(start: Vector2, end: Vector2, color: Color) -> void:
	var width := maxf(2.0, _scale)
	draw_line(to_pixels(start), to_pixels(end), color, width)
	draw_circle(to_pixels(start), width * 0.5, color)
	draw_circle(to_pixels(end), width * 0.5, color)


## Shared style boxes, created once per (look, size) instead of every frame.
func _rounded(fill: Color, radius: float) -> StyleBoxFlat:
	var key := "r%s/%d" % [fill.to_html(), int(radius)]
	if not _styles.has(key):
		var box := StyleBoxFlat.new()
		box.bg_color = fill
		box.set_corner_radius_all(int(radius))
		box.shadow_color = PugoPalette.CUT
		box.shadow_size = 2
		box.shadow_offset = Vector2(0, 2)
		_styles[key] = box
	return _styles[key]


func _outline(color: Color, width: float) -> StyleBoxFlat:
	var key := "o%s/%d" % [color.to_html(), int(width)]
	if not _styles.has(key):
		var box := StyleBoxFlat.new()
		box.draw_center = false
		box.border_color = color
		box.set_border_width_all(maxi(2, int(width * 0.6)))
		box.set_corner_radius_all(int(width * 2.0))
		_styles[key] = box
	return _styles[key]


## Scale (pixels per fine cell) and origin (pixel of cell 0,0 at the floor of
## the board's bottom-left) that fit a board in an area.
class Fit:
	var scale: float
	var origin: Vector2

	func _init(cell_scale: float, cell_origin: Vector2) -> void:
		scale = cell_scale
		origin = cell_origin
