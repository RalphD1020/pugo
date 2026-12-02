class_name PlayScreen
extends Control

## The one play surface: Living View while the run goes, Workshop while it is
## paused (RUN-ACTIVE-01), and the stage for lessons. Taps become simulation
## inputs while running (release Pugo, press a button, count by hand) and
## selection or construction while paused; the core editor refuses
## construction during a run regardless of what this screen shows.
##
## See also: /docs/concepts/ux.md, /game/src/domain/active_run.gd

signal back_requested
signal world_changed

const PALETTE := [
	[PugoIds.KIND_RAMP, "Ramp"],
	[PugoIds.KIND_BUTTON, "Button"],
	[PugoIds.KIND_COUNTER, "Counter"],
	[PugoIds.KIND_DISPLAY, "Display"],
	[PugoIds.KIND_RESERVOIR, "Reserve"],
]
const KIND_NAMES := {
	PugoIds.KIND_RAMP: "Ramp",
	PugoIds.KIND_BUTTON: "Button",
	PugoIds.KIND_COUNTER: "Counter",
	PugoIds.KIND_DROPPER: "Pugo",
	PugoIds.KIND_CATCHER: "Catcher",
	PugoIds.KIND_DISPLAY: "Display",
	PugoIds.KIND_RESERVOIR: "Reserve",
}
const REASON_TEXT := {
	PugoIds.REASON_OVERLAP: "That spot is already taken.",
	PugoIds.REASON_OUT_OF_BOUNDS: "That would leave the board.",
	PugoIds.REASON_BELOW_FLOOR: "Keep parts above the floor line.",
	PugoIds.REASON_CATCHER_TOO_HIGH: "The catcher stays below Pugo's shelf.",
	PugoIds.REASON_DROPPER_NOT_ON_LEDGE: "Pugo stays on the shelf.",
	PugoIds.REASON_PROTECTED: "Pugo and the catcher stay in every world.",
	PugoIds.REASON_RUN_ACTIVE: "Pause your world to change it.",
}
const RECOVERY_TEXT := {
	ProjectLibrary.Recovery.BACKUP:
	"Restored from your previous save. The last few moments may be missing.",
	ProjectLibrary.Recovery.DAMAGED:
	(
		"This world's last run couldn't be restored, so it can't continue. "
		+ "Your construction is safe and can carry on as a new world."
	),
}
const DRIVE_STEPS: Array[int] = [1, 2, 5, 10]
const DONE_PANEL_WIDTH := 420.0
const DONE_TEXT := (
	"You've learned to operate a counter and send an egg safely into the catcher. "
	+ "You can keep this world and keep building."
)
## K74 capacity in micro-joules (core kReservoirCapacity).
const RESERVE_CAPACITY_UJ := 100_000
const SAVE_FAILED_TEXT := (
	"Your world couldn't be saved. Your current session is still here; "
	+ "try again or export a copy before closing."
)
## Repeats of one narrative trigger (cracks, stuck eggs) play at most this often.
const NARRATIVE_COOLDOWN_TICKS := 600

var run := ActiveRun.new()
var library: ProjectLibrary
var lesson: LessonRunner
var router := FeedbackRouter.new()
var cues: CuePlayer
var clock: Callable
var placing := 0
var show_details := false
var board := BoardView.new()
var narrative: NarrativeDirector
## Lifetime Player statistics folded from personal runs (Workshop Journal).
var player_stats: PlayerStatistics
## Consent-gated semantic events to the local development sink.
var analytics := ProductAnalytics.new()
## Pugo's wardrobe, title and presentation preferences (shared with Home).
var profile: AvatarProfile
## Permanent achievements, catalog and completion (shared with Home).
var achievements: Achievements
## Chooses Pugo's one reaction per frame from committed facts and requests.
var director := PresentationDirector.new()
## True while the latest save attempt failed (persistence is not acknowledged).
var save_failing := false

var _records := ""
var _title := PugoTheme.label("", PugoTheme.HEADING_SIZE)
var _status := PugoTheme.label("", PugoTheme.FONT_SIZE, true)
## The project's Eggbucks, top-right of the project screen (ECON-001).
var _eggbucks := PugoTheme.label("", PugoTheme.HEADING_SIZE)
var _run_button := PugoTheme.button("Start", true)
## Device id -> DeviceFunction code, refreshed when the construction changes.
var _functions: Dictionary = {}
## Catalog code of the open lesson ("l01"), for analytics.
var _lesson_code := ""
## The shared editor banner: Pugo's name (only for his lines), message, Next.
## One surface for the game's own text and Pugo's optional lines.
var _banner := PugoTheme.row()
var _speaker := PugoTheme.label("", PugoTheme.FONT_SIZE)
var _message := PugoTheme.label("", PugoTheme.FONT_SIZE, true)
var _banner_next := PugoTheme.button("Next")
## Trigger -> tick it last played, so repeated failures never flood the banner.
var _cooldown: Dictionary = {}
var _palette := PugoTheme.row()
var _inspector := PugoTheme.column()
var _goal := PugoTheme.column()
var _done_panel := PugoTheme.panel()
var _objective_labels: Array[Label] = []
## [Label, Callable(state) -> String] pairs updated in place.
var _live: Array[Array] = []
var _live_part := 0
var _pause_dialog := ConfirmationDialog.new()
var _recover_dialog := ConfirmationDialog.new()


func _init(owner_library: ProjectLibrary, lesson_records: String, now: Callable) -> void:
	library = owner_library
	_records = lesson_records
	lesson = LessonRunner.new(lesson_records)
	narrative = NarrativeDirector.new(lesson_records)
	player_stats = PlayerStatistics.new(lesson_records)
	profile = AvatarProfile.new(lesson_records)
	achievements = Achievements.new(lesson_records)
	clock = now


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var page := PugoTheme.page()
	page.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_child(page)
	var layout := PugoTheme.column()
	page.add_child(layout)
	var header := PugoTheme.row()
	var back := PugoTheme.button("Back")
	back.pressed.connect(func() -> void: back_requested.emit())
	var titles := PugoTheme.column()
	titles.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	titles.add_child(_title)
	titles.add_child(_status)
	_run_button.pressed.connect(toggle_run)
	_eggbucks.name = "Eggbucks"
	_eggbucks.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	for control: Control in [back, titles, _eggbucks, _run_button]:
		header.add_child(control)
	layout.add_child(header)
	_speaker.custom_minimum_size = Vector2(96, 0)
	_message.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_banner_next.pressed.connect(show_next_message)
	_banner_next.visible = false
	for control: Control in [_speaker, _message, _banner_next]:
		_banner.add_child(control)
	layout.add_child(_banner)
	layout.add_child(_goal)
	var body := PugoTheme.row()
	body.size_flags_vertical = Control.SIZE_EXPAND_FILL
	board.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	board.size_flags_vertical = Control.SIZE_EXPAND_FILL
	board.part_tapped.connect(_on_part_tapped)
	board.empty_tapped.connect(_on_empty_tapped)
	board.part_dropped.connect(_on_part_dropped)
	board.knob_turned.connect(turn_reset_knob)
	body.add_child(board)
	var side := PugoTheme.panel()
	side.custom_minimum_size = Vector2(280, 0)
	var side_scroll := ScrollContainer.new()
	side_scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	side_scroll.add_child(_inspector)
	_inspector.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	side.add_child(side_scroll)
	body.add_child(side)
	layout.add_child(body)
	for entry: Array in PALETTE:
		var kind := int(entry[0])
		var tool := PugoTheme.button(str(entry[1]))
		tool.toggle_mode = true
		tool.pressed.connect(func() -> void: choose_tool(kind))
		_palette.add_child(tool)
	layout.add_child(_palette)
	_setup_dialogs()
	_setup_done_panel()
	cues = CuePlayer.new()
	add_child(cues)
	apply_profile()
	_refresh()


## Applies Pugo's wardrobe and presentation preferences (presentation only:
## never changes mechanics, Eggbucks or rewards).
func apply_profile() -> void:
	board.pugo.set_motion(profile.motion)
	board.pugo.set_avatar_visible(profile.show_avatar)
	board.pugo.set_appearance(profile.appearance(achievements.owned_cosmetics()))
	director.quiet = profile.quiet


## Lesson completion receipts (stable across lesson runner replacement).
func lesson_completed(code: String) -> bool:
	return lesson.is_completed(code)


## A Player milestone outside the simulation (a world created): counted once,
## then any achievement it completes.
func note_milestone(metric: String) -> void:
	player_stats.count(metric)
	player_stats.flush()
	_check_achievements(player_stats.changed.duplicate(), false)


## Evaluates achievements that depend on `changed` metrics (all when empty),
## records receipts once and announces them as one grouped message.
func _check_achievements(changed: Array, catching_up: bool) -> Array[String]:
	var fresh := achievements.evaluate(player_stats, lesson_completed, changed)
	if fresh.is_empty():
		return fresh
	achievements.save()
	for id: String in fresh:
		analytics.record(
			"achievement_unlocked",
			{"achievement_id": id},
			"lesson" if is_lesson() else "personal_project",
			"local_canonical"
		)
	var first := Achievements.lookup(fresh[0])
	var text := "Achievement unlocked: %s — %s" % [first["title"], first["description"]]
	if fresh.size() > 1:
		text = "%d achievements unlocked. See your Workshop Journal." % fresh.size()
	elif first.has("cosmetic"):
		text += (
			" New for Pugo's wardrobe: %s." % AvatarProfile.COSMETICS[first["cosmetic"]]["label"]
		)
	narrative.push(NarrativeDirector.ACHIEVEMENT, text)
	if not catching_up:
		director.request(PresentationDirector.ACHIEVEMENT_UNLOCKED, Time.get_ticks_msec())
	board.pugo.set_appearance(profile.appearance(achievements.owned_cosmetics()))
	return fresh


func _setup_dialogs() -> void:
	_pause_dialog.title = "Pause your little world?"
	_pause_dialog.dialog_text = (
		"Your machines will stop progressing until you resume. "
		+ "Your creations and progress will be kept."
	)
	_pause_dialog.ok_button_text = "Pause and edit"
	_pause_dialog.cancel_button_text = "Keep running"
	_pause_dialog.confirmed.connect(confirm_pause)
	_recover_dialog.title = "Continue as a new world?"
	_recover_dialog.dialog_text = (
		"This world's saved run couldn't be restored, so it can't continue. "
		+ "Your construction can carry on as a new world with its own run; "
		+ "this one stays as it is until you delete it."
	)
	_recover_dialog.ok_button_text = "Continue as new world"
	_recover_dialog.cancel_button_text = "Not now"
	_recover_dialog.confirmed.connect(continue_as_new_world)
	add_child(_pause_dialog)
	add_child(_recover_dialog)


func _setup_done_panel() -> void:
	_done_panel.visible = false
	_done_panel.set_anchors_and_offsets_preset(Control.PRESET_CENTER)
	_done_panel.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_done_panel.grow_vertical = Control.GROW_DIRECTION_BOTH
	_fit_done_panel()
	resized.connect(_fit_done_panel)
	var stack := PugoTheme.column()
	stack.add_child(PugoTheme.label("Lesson complete!", PugoTheme.HEADING_SIZE))
	stack.add_child(PugoTheme.label(DONE_TEXT, PugoTheme.FONT_SIZE, true))
	var keep := PugoTheme.button("Keep this world", true)
	keep.pressed.connect(keep_lesson_world)
	var leave := PugoTheme.button("Back to lessons")
	leave.pressed.connect(func() -> void: back_requested.emit())
	stack.add_child(keep)
	stack.add_child(leave)
	_done_panel.add_child(stack)
	add_child(_done_panel)


func done_panel_width() -> float:
	return _done_panel.custom_minimum_size.x


## At most DONE_PANEL_WIDTH, never wider than the window minus its margins.
func _fit_done_panel() -> void:
	var available := size.x - 2.0 * PugoTheme.page_margin(Vector2(get_window().size))
	_done_panel.custom_minimum_size = Vector2(minf(DONE_PANEL_WIDTH, maxf(0.0, available)), 0)


## Opens a library Project (the active run if it has one).
func open_project(id: String) -> bool:
	lesson = LessonRunner.new(_records)
	_done_panel.visible = false
	if not run.open(id, library.load_world(id), library):
		return false
	_show()
	_editor_note(str(RECOVERY_TEXT.get(run.recovery, "")))
	return true


## Opens a lesson scenario as an isolated, running world (never saved).
func open_lesson(lesson_id: int) -> bool:
	if not lesson.load(lesson_id):
		return false
	_done_panel.visible = false
	run.open("", {"project": lesson.lesson.scenario()})
	run.start(clock.call())
	_cooldown.clear()
	_show()
	_lesson_code = "l%02d" % lesson_id
	analytics.record(
		"lesson_started",
		{"lesson_id": _lesson_code, "replay": narrative.has_seen("lesson_entered")},
		"lesson",
		"client_observation"
	)
	narrative.on_event("lesson_entered")
	show_next_message()
	return true


func is_lesson() -> bool:
	return run.project_id == ""


## Start, or ask before pausing (pausing never loses progress).
func toggle_run() -> void:
	if run.is_running():
		_pause_dialog.popup_centered()
	elif run.is_protected():
		_recover_dialog.popup_centered()
	else:
		run.resume(clock.call())
		director.request(PresentationDirector.RESUMED, Time.get_ticks_msec())
		if not is_lesson():
			library.set_active_project(run.project_id)
			analytics.record(
				"project_run_started",
				{"device_count": (run.project.describe().get("devices", []) as Array).size()},
				"personal_project",
				"client_observation"
			)
		_save()
		_refresh()


func confirm_pause() -> void:
	run.pause(clock.call())
	board.react(PresentationDirector.PAUSED)
	if not is_lesson():
		analytics.record(
			"project_run_paused",
			{"simulation_seconds": floori(run.session.tick() / float(PugoIds.TICK_RATE))},
			"personal_project",
			"local_canonical"
		)
	_save()
	_refresh()


## A world whose saved run was lost carries its design on as a new world with
## its own run; the protected world stays until the player deletes it.
func continue_as_new_world() -> String:
	var id := library.create(run.project.to_bytes(), int(Time.get_unix_time_from_system()))
	if id == "" or not open_project(id):
		_editor_note("That world could not be saved.")
		return ""
	world_changed.emit()
	return id


func choose_tool(kind: int) -> void:
	placing = 0 if placing == kind else kind
	_refresh()


## One frame: advance toward the eligible tick, present, react, check lessons.
func step_frame() -> void:
	if not run.session.is_running():
		return
	var now: int = clock.call()
	var catching_up := run.backlog(now) > ActiveRun.MAX_TICKS_PER_CALL
	var events := run.advance(now)
	board.show_state(run.session.bodies(), run.session.parts(), run.session.spills())
	for cue: StringName in router.cues_for(events, catching_up):
		cues.play(cue)
	_route_narrative(events, catching_up)
	if not is_lesson():
		player_stats.fold(run.run_id, events, run.session.tick() - 1, _functions)
		if not player_stats.changed.is_empty():
			_check_achievements(player_stats.changed.duplicate(), catching_up)
	if is_lesson() and lesson.observe(events):
		_done_panel.visible = true
		narrative.on_event("lesson_complete", catching_up)
		director.request(PresentationDirector.LESSON_COMPLETE, Time.get_ticks_msec())
		_check_achievements([], catching_up)
	var reaction := director.select(events, run.run_id, catching_up, Time.get_ticks_msec())
	if reaction != &"":
		board.react(reaction)
		analytics.record(
			"lesson_completed",
			{
				"lesson_id": _lesson_code,
				"simulation_seconds": floori(run.session.tick() / float(PugoIds.TICK_RATE))
			},
			"lesson",
			"local_canonical"
		)
	if _message.text == "":
		show_next_message()
	if not events.is_empty():
		_update_goal_marks()
		_update_inspector_values()
	_update_status(catching_up)


func _process(_delta: float) -> void:
	step_frame()


func keep_lesson_world() -> String:
	var id := library.create(run.project.to_bytes(), int(Time.get_unix_time_from_system()))
	_editor_note("Saved to your Projects." if id != "" else "That world could not be saved.")
	world_changed.emit()
	return id


func save_now() -> void:
	_save()


func _save() -> void:
	if is_lesson() or run.project_id == "":
		return
	var now := int(Time.get_unix_time_from_system())
	var saved := false
	if run.started:
		saved = library.save_world(
			run.project_id,
			run.project.to_bytes(),
			run.session.checkpoint(),
			run.ledger.to_bytes(),
			now,
			run.run_id,
			run.watermark()
		)
	else:
		saved = library.save_project(run.project_id, run.project.to_bytes(), now)
	if saved:
		player_stats.flush()
	# Never report persistence that did not happen; say it once per failure streak.
	if not saved and not save_failing:
		_editor_note(SAVE_FAILED_TEXT)
	elif saved and save_failing and _message.text == SAVE_FAILED_TEXT:
		_editor_note("")
	save_failing = not saved


func _show() -> void:
	placing = 0
	board.selected = 0
	_index_functions()
	board.show_project(run.project.describe())
	board.show_state(run.session.bodies(), run.session.parts(), run.session.spills())
	_refresh()


func _on_part_tapped(part_id: int) -> void:
	var entry := board.part_info(part_id)
	if run.is_running():
		match int(entry.get("kind", 0)):
			PugoIds.KIND_DROPPER:
				run.submit(part_id, PugoIds.PORT_RELEASE)
			PugoIds.KIND_BUTTON:
				run.submit(part_id, PugoIds.PORT_PRESSED)
			PugoIds.KIND_COUNTER:
				run.submit(part_id, PugoIds.PORT_INCREMENT)
	board.selected = part_id
	_refresh()


## Committed events become banner beats. Lessons offer Pugo's lines;
## sandbox play gets only the game's literal diagnostics. Repeats of a
## trigger wait out a cooldown, and catch-up plays nothing.
func _route_narrative(events: PackedInt64Array, catching_up: bool) -> void:
	for base: int in range(0, events.size() - PugoIds.EVENT_STRIDE + 1, PugoIds.EVENT_STRIDE):
		var trigger := ""
		match int(events[base + PugoIds.EVENT_KIND]):
			PugoIds.EVENT_COUNTED:
				trigger = (
					"first_count"
					if int(events[base + PugoIds.EVENT_ORIGIN]) == PugoIds.ORIGIN_MANUAL
					else ""
				)
			PugoIds.EVENT_ACCEPTED:
				trigger = "first_catch"
			PugoIds.EVENT_FRACTURED:
				trigger = "egg_broke"
			PugoIds.EVENT_TRAPPED:
				trigger = "egg_trapped"
		var tick := int(events[base + PugoIds.EVENT_TICK])
		if (
			trigger == ""
			or (
				tick
				< int(_cooldown.get(trigger, -NARRATIVE_COOLDOWN_TICKS)) + NARRATIVE_COOLDOWN_TICKS
			)
		):
			continue
		_cooldown[trigger] = tick
		narrative.on_event(trigger, catching_up, is_lesson())


## Shows the next queued banner message, or clears the banner.
func show_next_message() -> void:
	var message := narrative.next_message()
	var idle := message == null
	_speaker.text = "" if idle else String(message.speaker)
	_speaker.visible = _speaker.text != ""
	_message.text = "" if idle else message.text
	_banner_next.visible = narrative.pending() > 0


## Literal game text (refusal reasons, save recovery); "" clears it.
func _editor_note(text: String) -> void:
	_speaker.text = ""
	_speaker.visible = false
	_message.text = text
	_banner_next.visible = narrative.pending() > 0


## A live reset turn on a counter: no confirmation, a real mechanical
## actuation that zeroes only that register (lifetime and the run continue).
func turn_reset_knob(part_id: int) -> void:
	if run.is_running():
		run.submit(part_id, PugoIds.PORT_RESET)


func _on_empty_tapped(cell: Vector2i) -> void:
	board.selected = 0
	if placing != 0:
		_apply({"kind": PugoIds.EDIT_PLACE, "part_kind": placing, "x": cell.x, "y": cell.y})
	_refresh()


func _on_part_dropped(part_id: int, cell: Vector2i) -> void:
	var entry := board.part_info(part_id)
	var target := cell
	if int(entry.get("kind", 0)) == PugoIds.KIND_DROPPER:
		target.y = int(entry["y"])  # Pugo slides along the shelf only
	_apply({"kind": PugoIds.EDIT_MOVE, "target": part_id, "x": target.x, "y": target.y})


## A construction edit with a plain reason on refusal.
func _apply(change: Dictionary) -> int:
	var reason := int(run.edit(change)["reason"])
	_editor_note(
		(
			""
			if reason == PugoIds.REASON_OK
			else str(REASON_TEXT.get(reason, "That doesn't fit there."))
		)
	)
	if reason != PugoIds.REASON_OK:
		analytics.record(
			"construction_rejected",
			{"operation": "edit_%d" % int(change.get("kind", 0)), "reason": "reason_%d" % reason},
			"lesson" if is_lesson() else "personal_project",
			"local_canonical"
		)
	if reason == PugoIds.REASON_OK:
		board.show_project(run.project.describe(), true)
		_index_functions()
		_save()
	return reason


## Device id -> function code for per-family Player statistics.
func _index_functions() -> void:
	_functions.clear()
	for device: Dictionary in run.project.describe().get("devices", []):
		_functions[int(device["id"])] = int(device.get("function", PugoIds.DEVICE_NONE))


func _refresh() -> void:
	var described: Dictionary = run.project.describe()
	_title.text = str(described.get("name", ""))
	var running := run.is_running()
	if running:
		_run_button.text = "Pause"
	elif run.is_protected():
		_run_button.text = "Continue as new world"
	else:
		_run_button.text = "Resume" if run.started else "Start"
	_palette.visible = not running and not is_lesson()
	for index: int in _palette.get_child_count():
		var tool := _palette.get_child(index) as Button
		tool.button_pressed = int(PALETTE[index][0]) == placing
	board.editing = not running
	board.queue_redraw()
	_rebuild_goal()
	_rebuild_inspector(described)
	_update_status(false)


func _update_status(catching_up: bool) -> void:
	var stats := run.session.stats()
	var seconds := floori(run.session.tick() / float(PugoIds.TICK_RATE))
	var state := "Catching up…" if catching_up else ("Running" if run.is_running() else "Paused")
	var journeys := int(stats[PugoIds.STAT_JOURNEYS]) if stats.size() > 0 else 0
	_status.text = (
		"%s · %s · %d %s"
		% [state, _duration(seconds), journeys, "journey" if journeys == 1 else "journeys"]
	)
	var balance := "%d Eggbucks" % eggbucks()
	if _eggbucks.text != balance:
		_eggbucks.text = balance


## A reserve's power state, independent of whether it is built correctly:
## every store starts empty and only real harvested work fills it.
static func power_status(stored_microjoules: int) -> String:
	if stored_microjoules <= 0:
		return "Waiting for power — link a catcher's harvest to wind it."
	if stored_microjoules >= RESERVE_CAPACITY_UJ:
		return "Fully wound"
	return "Holding work"


## Project-wide [manual, automatic] Device outcomes, derived from the
## per-Device statistics (never a second store).
func device_outcomes() -> Array[int]:
	var stats := run.session.device_stats()
	var split: Array[int] = [0, 0]
	for base: int in range(
		0, stats.size() - PugoIds.DEVICE_STAT_STRIDE + 1, PugoIds.DEVICE_STAT_STRIDE
	):
		split[0] += int(stats[base + PugoIds.DEVICE_STAT_MANUAL])
		split[1] += int(stats[base + PugoIds.DEVICE_STAT_AUTOMATIC])
	return split


## The run's spendable Eggbucks balance.
func eggbucks() -> int:
	var ledger := run.session.economy()
	return int(ledger[PugoIds.ECON_BALANCE]) if ledger.size() > PugoIds.ECON_BALANCE else 0


static func _duration(seconds: int) -> String:
	if seconds < 3600:
		return "%d min %d s" % [floori(seconds / 60.0), seconds % 60]
	if seconds < 86400:
		return "%d h %d min" % [floori(seconds / 3600.0), floori((seconds % 3600) / 60.0)]
	return "Day %d" % (floori(seconds / 86400.0) + 1)


func _rebuild_goal() -> void:
	for child: Node in _goal.get_children():
		child.queue_free()
	_goal.visible = is_lesson()
	if not is_lesson():
		return
	_goal.add_child(PugoTheme.label(str(lesson.text.get("goal", "")), PugoTheme.HEADING_SIZE))
	_objective_labels.clear()
	for index: int in (lesson.text.get("objectives", []) as Array).size():
		var objective := PugoTheme.label("")
		_objective_labels.append(objective)
		_goal.add_child(objective)
	_update_goal_marks()
	var hint := PugoTheme.button("Hint")
	var hint_text := PugoTheme.label("", PugoTheme.FONT_SIZE, true)
	hint.pressed.connect(func() -> void: hint_text.text = lesson.next_hint())
	_goal.add_child(hint)
	_goal.add_child(hint_text)


## Ticks each objective as it is met, without rebuilding the hint ladder.
func _update_goal_marks() -> void:
	var objectives: Array = lesson.text.get("objectives", [])
	for index: int in _objective_labels.size():
		var done := lesson.objective_done(index)
		_objective_labels[index].text = ("✓ " if done else "○ ") + str(objectives[index])
		_objective_labels[index].theme_type_variation = &"" if done else &"MutedLabel"


## Rebinds the inspector to the selection: called when the selection, the
## construction or the run state changes, never for ordinary simulation events.
func _rebuild_inspector(described: Dictionary) -> void:
	for child: Node in _inspector.get_children():
		child.queue_free()
	_live.clear()
	if board.selected == 0:
		_inspector.add_child(PugoTheme.label("My little world", PugoTheme.HEADING_SIZE))
		_live_label(
			func(_state: PackedInt64Array) -> String:
				var ledger := run.session.economy()
				return (
					"Lifetime Eggbucks: %d"
					% (
						int(ledger[PugoIds.ECON_EARNED])
						if ledger.size() > PugoIds.ECON_EARNED
						else 0
					)
				)
		)
		_live_label(
			func(_state: PackedInt64Array) -> String:
				var split := device_outcomes()
				return "Device outcomes: %d by hand · %d automatic" % [split[0], split[1]]
		)
		_live_label(
			func(_state: PackedInt64Array) -> String:
				return "Journeys completed: %d" % _stat(PugoIds.STAT_JOURNEYS)
		)
		_live_label(
			func(_state: PackedInt64Array) -> String:
				return "Work harvested: %.1f mJ" % (_stat(PugoIds.STAT_HARVESTED) / 1000.0)
		)
		_live_label(
			func(_state: PackedInt64Array) -> String:
				return (
					"Broken eggs: %d · Stuck eggs: %d"
					% [_stat(PugoIds.STAT_FRACTURES), _stat(PugoIds.STAT_TRAPPED)]
				),
			PugoTheme.FONT_SIZE,
			true
		)
		var hint := (
			"Tap Pugo, the button or the counter."
			if run.is_running()
			else "Pick a part below, then tap the board."
		)
		_inspector.add_child(PugoTheme.label(hint, PugoTheme.FONT_SIZE, true))
		_live_part = 0
		_update_inspector_values()
		return
	var entry := board.part_info(board.selected)
	if entry.is_empty():
		return
	var kind := int(entry["kind"])
	_inspector.add_child(PugoTheme.label(str(KIND_NAMES.get(kind, "Part")), PugoTheme.HEADING_SIZE))
	_add_live_details(kind, int(entry["id"]))
	if run.is_running():
		_inspector.add_child(
			PugoTheme.label("Pause your world to change it.", PugoTheme.FONT_SIZE, true)
		)
		return
	_add_settings(entry)
	_add_connections(entry, described)


func _add_live_details(kind: int, part_id: int) -> void:
	_live_part = part_id
	match kind:
		PugoIds.KIND_COUNTER, PugoIds.KIND_DISPLAY:
			_live_label(
				func(state: PackedInt64Array) -> String:
					return "Total: %d" % state[PugoIds.PART_VALUE],
				PugoTheme.HEADING_SIZE
			)
			if kind == PugoIds.KIND_COUNTER:
				_live_label(
					func(state: PackedInt64Array) -> String:
						return "Lifetime: %d" % state[PugoIds.PART_LIFETIME],
					PugoTheme.FONT_SIZE,
					true
				)
				if run.is_running():
					# The accessible equivalent of the knob gesture: the same actuation.
					var knob := PugoTheme.button("Turn the reset knob")
					knob.pressed.connect(func() -> void: turn_reset_knob(part_id))
					_inspector.add_child(knob)
			var toggle := PugoTheme.button(
				"Hide counting details" if show_details else "Counting details"
			)
			toggle.pressed.connect(
				func() -> void:
					show_details = not show_details
					_refresh()
			)
			_inspector.add_child(toggle)
			if show_details:
				_live_label(
					func(state: PackedInt64Array) -> String:
						return "By hand: %d" % state[PugoIds.PART_MANUAL]
				)
				_live_label(
					func(state: PackedInt64Array) -> String:
						return "By machine: %d" % state[PugoIds.PART_MACHINE]
				)
				_live_label(
					func(state: PackedInt64Array) -> String:
						return "Waiting: %d" % state[PugoIds.PART_PENDING],
					PugoTheme.FONT_SIZE,
					true
				)
		PugoIds.KIND_RESERVOIR:
			_live_label(
				func(state: PackedInt64Array) -> String:
					return power_status(int(state[PugoIds.PART_VALUE]))
			)
			_live_label(
				func(state: PackedInt64Array) -> String:
					return "Stored work: %.1f of 100 mJ" % (state[PugoIds.PART_VALUE] / 1000.0)
			)
			_live_label(
				func(state: PackedInt64Array) -> String:
					return (
						"Received: %.1f mJ · Used: %.1f mJ"
						% [
							state[PugoIds.PART_MANUAL] / 1000.0,
							state[PugoIds.PART_MACHINE] / 1000.0
						]
					),
				PugoTheme.FONT_SIZE,
				true
			)
		PugoIds.KIND_CATCHER:
			_live_label(
				func(state: PackedInt64Array) -> String:
					return "Journeys caught: %d" % state[PugoIds.PART_VALUE]
			)
		PugoIds.KIND_DROPPER:
			_live_label(
				func(state: PackedInt64Array) -> String:
					return "Eggs released: %d" % state[PugoIds.PART_VALUE]
			)
		PugoIds.KIND_BUTTON:
			_live_label(
				func(state: PackedInt64Array) -> String:
					var presses := int(state[PugoIds.PART_VALUE])
					return "Pressed %d %s" % [presses, "time" if presses == 1 else "times"]
			)
	_update_inspector_values()


## A label whose text comes from `text_for(selected part state)`.
func _live_label(
	text_for: Callable, font_size: int = PugoTheme.FONT_SIZE, muted: bool = false
) -> void:
	var label := PugoTheme.label("", font_size, muted)
	_inspector.add_child(label)
	_live.append([label, text_for])


## Writes changed values into the existing inspector labels; buttons and
## layout are untouched, so a running machine never pulls a control away from
## the player's finger.
func _update_inspector_values() -> void:
	var state: PackedInt64Array = board.part_states.get(_live_part, PackedInt64Array())
	if state.is_empty():
		state.resize(PugoIds.PART_STRIDE)
	for entry: Array in _live:
		var label := entry[0] as Label
		var text: String = (entry[1] as Callable).call(state)
		if label.text != text:
			label.text = text


func _stat(index: int) -> int:
	var stats := run.session.stats()
	return int(stats[index]) if stats.size() > index else 0


func _add_settings(entry: Dictionary) -> void:
	var params: Dictionary = (entry["params"] as Dictionary).duplicate()
	var part_id := int(entry["id"])
	var change := func(key: String, value: Variant) -> void:
		params[key] = value
		_apply({"kind": PugoIds.EDIT_PARAMS, "target": part_id, "params": params})
		_refresh()
	match int(entry["kind"]):
		PugoIds.KIND_RAMP:
			_setting("Longer", func() -> void: change.call("length", int(params["length"]) + 1))
			_setting("Shorter", func() -> void: change.call("length", int(params["length"]) - 1))
			_setting("Flip", func() -> void: change.call("mirrored", not bool(params["mirrored"])))
			_setting(
				"Padding: on" if bool(params["padded"]) else "Padding: off",
				func() -> void: change.call("padded", not bool(params["padded"]))
			)
		PugoIds.KIND_CATCHER:
			_setting(
				"Padding: on" if bool(params["padded"]) else "Padding: off",
				func() -> void: change.call("padded", not bool(params["padded"]))
			)
		PugoIds.KIND_DROPPER:
			_setting(
				"Repeat: on" if bool(params["auto_release"]) else "Repeat: off",
				func() -> void: change.call("auto_release", not bool(params["auto_release"]))
			)
		PugoIds.KIND_COUNTER:
			var step := int(params.get("step", 1))
			var next := DRIVE_STEPS[(DRIVE_STEPS.find(step) + 1) % DRIVE_STEPS.size()]
			_setting("Advance by %d" % step, func() -> void: change.call("step", next))
	if not [PugoIds.KIND_DROPPER, PugoIds.KIND_CATCHER].has(int(entry["kind"])):
		_setting(
			"Remove",
			func() -> void:
				_apply({"kind": PugoIds.EDIT_REMOVE, "target": part_id})
				board.selected = 0
				_refresh()
		)


func _add_connections(entry: Dictionary, described: Dictionary) -> void:
	var outputs := {
		PugoIds.KIND_BUTTON:
		[[PugoIds.PORT_PRESSED, PugoIds.KIND_COUNTER, PugoIds.PORT_INCREMENT, "Count each press"]],
		PugoIds.KIND_CATCHER:
		[
			[
				PugoIds.PORT_ACCEPTED,
				PugoIds.KIND_COUNTER,
				PugoIds.PORT_INCREMENT,
				"Count each journey"
			],
			[PugoIds.PORT_HARVEST, PugoIds.KIND_RESERVOIR, PugoIds.PORT_CHARGE, "Wind a reserve"]
		],
		PugoIds.KIND_COUNTER:
		[[PugoIds.PORT_COUNT, PugoIds.KIND_DISPLAY, PugoIds.PORT_VALUE, "Show on a display"]],
		PugoIds.KIND_RESERVOIR:
		[[PugoIds.PORT_SUPPLY, PugoIds.KIND_COUNTER, PugoIds.PORT_POWER, "Power a counter"]],
	}
	var part_id := int(entry["id"])
	for option: Array in outputs.get(int(entry["kind"]), []):
		for other: Dictionary in described["parts"]:
			if int(other["kind"]) != int(option[1]):
				continue
			var change := {
				"kind": PugoIds.EDIT_ADD_LINK,
				"from": part_id,
				"from_port": int(option[0]),
				"to": int(other["id"]),
				"to_port": int(option[2])
			}
			if run.project.check_edit(change) == PugoIds.REASON_OK:
				_setting(
					"%s (#%d)" % [option[3], int(other["id"])],
					func() -> void:
						_apply(change)
						_refresh()
				)
	for link: Dictionary in described["links"]:
		if int(link["from"]) == part_id or int(link["to"]) == part_id:
			var link_id := int(link["id"])
			_setting(
				"Disconnect #%d → #%d" % [int(link["from"]), int(link["to"])],
				func() -> void:
					_apply({"kind": PugoIds.EDIT_REMOVE_LINK, "target": link_id})
					_refresh()
			)


func _setting(text: String, action: Callable) -> void:
	var control := PugoTheme.button(text)
	control.pressed.connect(action)
	_inspector.add_child(control)
