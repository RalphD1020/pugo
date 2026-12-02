extends TestCase

## End-to-end functional flows through the real screens: every screen fills
## the window, a new world, interaction while running, paused construction, reset, and L01
## completed from a real tap and a real safe journey, then kept. Time comes
## from an injected clock so the flows are deterministic.
##
## See also: /game/src/app

const ROOT := "user://test_app_library"
const RECORDS := "user://test_app_lessons.cfg"
const SECOND := 1_000_000

var _now := 0


func _init() -> void:
	suite_name = "APP"


func _app() -> PugoApp:
	_wipe(ROOT)
	DirAccess.remove_absolute(RECORDS)
	var app := PugoApp.new(ROOT, RECORDS)
	app.play.clock = func() -> int: return _now
	(Engine.get_main_loop() as SceneTree).root.add_child(app)
	return app


func _frames(app: PugoApp, seconds: int) -> void:
	for _second: int in seconds:
		_now += SECOND
		app.play.step_frame()


func _part_of(app: PugoApp, kind: int) -> int:
	for part: Dictionary in app.play.run.project.describe()["parts"]:
		if int(part["kind"]) == kind:
			return int(part["id"])
	return 0


func _value(app: PugoApp, part_id: int) -> int:
	return int(
		app.play.board.part_states.get(part_id, PackedInt64Array([0, 0, -1]))[PugoIds.PART_VALUE]
	)


func test_every_screen_fills_the_window() -> void:
	var app := _app()
	await await_frames(2)
	var window := app.get_viewport_rect().size
	assert_true(window.x > 0.0 and window.y > 0.0, "a real window")
	assert_eq(app.size, window, "the app fills the window")
	for screen: Control in [app.home, app.play, app.lessons]:
		assert_eq(screen.size, window, "%s fills the window" % screen.get_class())
	app.home.create_world(PugoIds.TEMPLATE_STARTER, "")
	await await_frames(2)
	assert_true(
		app.play.board.size.x > 0.0 and app.play.board.size.y > 0.0, "the board has room to draw"
	)
	app.free()


func test_short_landscape_layout_stays_inside_the_window() -> void:
	var window := (Engine.get_main_loop() as SceneTree).root
	var original := window.size
	window.size = Vector2i(640, 360)
	var app := _app()
	await await_frames(2)
	app.start_lesson(PugoIds.LESSON_HELLO_PUGO)
	await await_frames(2)
	var area := app.get_viewport_rect().size
	assert_eq(
		area, Vector2(window.size), "one UI unit per screen point: a 48-unit target stays 48 points"
	)
	assert_eq(
		PugoTheme.page_margin(Vector2(window.size)),
		PugoTheme.PAGE_MARGIN_COMPACT,
		"compact margins on a short screen"
	)
	var page := app.play.get_child(0) as PugoPage
	assert_eq(
		page.get_theme_constant("margin_left"),
		PugoTheme.PAGE_MARGIN_COMPACT,
		"the play page uses them"
	)
	assert_eq(
		app.play.done_panel_width(),
		minf(PlayScreen.DONE_PANEL_WIDTH, area.x - 2.0 * PugoTheme.PAGE_MARGIN_COMPACT),
		"the completion panel fits the window"
	)
	assert_eq(app.play.size, area, "the play screen fills the short window")
	app.free()
	window.size = original
	await await_frames(1)


func test_a_new_world_runs_and_counts_presses() -> void:
	var app := _app()
	await await_frames(1)
	var id := app.home.create_world(PugoIds.TEMPLATE_STARTER, "")
	assert_eq(app.library.list().size(), 1, "saved to the library")
	assert_true(app.play.visible, "opens the world")
	assert_eq(app.play.run.project_id, id, "the new world")
	assert_false(app.play.run.is_running(), "waits for Start")
	app.play.toggle_run()
	assert_true(app.play.run.is_running(), "started")
	assert_eq(app.library.active_project(), id, "the one active run")
	var button := _part_of(app, PugoIds.KIND_BUTTON)
	var counter := _part_of(app, PugoIds.KIND_COUNTER)
	app.play.board.part_tapped.emit(button)
	_frames(app, 2)
	assert_true(_value(app, counter) >= 1, "a tap counts while running")
	assert_true(app.play.eggbucks() >= 1, "the Little Clicker Device earned Eggbucks")
	assert_true(
		app.play.device_outcomes()[0] >= 1,
		"the Device's outcomes are attributed to the hand that pressed"
	)
	app.play.save_now()
	app.home.refresh()
	var clicked := false
	for text: String in _texts(app.home):
		clicked = clicked or text.begins_with("Things you've clicked")
	assert_true(clicked, "the Workshop Journal fills in from the run")
	var shown := _texts(app.play)
	assert_true(shown.has("%d Eggbucks" % app.play.eggbucks()), "the balance shows top-right")
	app.free()


func test_save_failures_are_reported_truthfully() -> void:
	var app := _app()
	await await_frames(1)
	app.home.create_world(PugoIds.TEMPLATE_CLICKER, "Fragile")
	app.play.toggle_run()
	var healthy := app.play.library
	app.play.library = RefusingLibrary.new(healthy.root)
	app.play.save_now()
	assert_true(app.play.save_failing, "the failure is recorded")
	assert_true(_texts(app.play).has(PlayScreen.SAVE_FAILED_TEXT), "and explained, not hidden")
	app.play.library = healthy
	app.play.save_now()
	assert_false(app.play.save_failing, "a later save recovers")
	assert_false(_texts(app.play).has(PlayScreen.SAVE_FAILED_TEXT), "and the warning clears")
	app.free()


func test_analytics_never_carries_player_text() -> void:
	var app := _app()
	await await_frames(1)
	app.play.analytics.set_consent(true)
	app.home.create_world(PugoIds.TEMPLATE_CLICKER, "TOPSECRET Zebra Notes")
	app.play.toggle_run()
	_frames(app, 10)
	app.play.confirm_pause()
	app.play.board.empty_tapped.emit(Vector2i(-50, -50))
	app.start_lesson(PugoIds.LESSON_HELLO_PUGO)
	assert_true(app.play.analytics.pending.size() >= 2, "lifecycle events reached the local sink")
	for event: Dictionary in app.play.analytics.pending:
		assert_false(
			var_to_str(event).contains("TOPSECRET"),
			"player text never enters an analytics payload (%s)" % event["event"]
		)
	app.free()


func test_achievements_wardrobe_and_presentation_are_cohesive() -> void:
	var app := _app()
	await await_frames(1)
	app.start_lesson(PugoIds.LESSON_HELLO_PUGO)
	app.play.board.part_tapped.emit(_part_of(app, PugoIds.KIND_BUTTON))
	_frames(app, 20)
	assert_true(app.play.lesson.lesson.is_complete(), "L01 completes")
	assert_true(
		app.play.achievements.unlocked.has("first_steps.youre_hired"),
		"completing L01 earns You're Hired!"
	)
	assert_true(
		(
			app.play.director.history.has(PresentationDirector.LESSON_COMPLETE)
			or app.play.director.history.has(PresentationDirector.ACHIEVEMENT_UNLOCKED)
			or app.play.director.history.has(PresentationDirector.RELEASE_EGG)
		),
		"Pugo reacted through the director"
	)
	var announcement := "Achievement unlocked: You're Hired!"
	var announced := app.play._message.text.begins_with(announcement)
	for message: NarrativeMessage in app.play.narrative.history:
		announced = announced or message.text.begins_with(announcement)
	app.play.show_next_message()
	app.play.show_next_message()
	for message: NarrativeMessage in app.play.narrative.history:
		announced = announced or message.text.begins_with(announcement)
	assert_true(announced, "the achievement is announced once, plainly")
	app.home.refresh()
	assert_true(app.home.wear("pugo.chest.recruit_ribbon", true), "the earned ribbon can be worn")
	assert_eq(
		app.play.board.pugo.accessories.cosmetics,
		["pugo.chest.recruit_ribbon"],
		"Pugo wears it in the Workshop"
	)
	assert_false(
		app.home.wear("pugo.face.executive_spectacles", true), "unearned items stay locked"
	)
	var texts := _texts(app.home)
	assert_true(
		texts.has("Achievements: 1/%d" % Achievements.DEFINITIONS.size()),
		"the Journal counts achievements"
	)
	app.home.set_preference("motion", AvatarProfile.Motion.MINIMAL)
	app.home.set_preference("quiet", true)
	app.home.set_preference("show_avatar", false)
	assert_eq(
		[app.play.board.pugo.motion, app.play.director.quiet, app.play.board.pugo.pivot.visible],
		[AvatarProfile.Motion.MINIMAL, true, false],
		"preferences apply immediately"
	)
	app.home.greet()
	assert_true(
		_texts(app.home).has(HomeScreen.GREETING), "tapping Pugo greets (presentation only)"
	)
	app.free()


func test_presentation_never_changes_the_simulation() -> void:
	var digests: Array[String] = []
	for quiet: bool in [false, true]:
		var app := _app()
		await await_frames(1)
		app.play.profile.quiet = quiet
		app.play.profile.show_avatar = not quiet
		app.play.profile.motion = (
			AvatarProfile.Motion.MINIMAL if quiet else AvatarProfile.Motion.STANDARD
		)
		app.play.apply_profile()
		app.home.create_world(PugoIds.TEMPLATE_STARTER, "Same world")
		app.play.toggle_run()
		_frames(app, 30)
		digests.append(app.play.run.session.digest())
		app.free()
	assert_eq(
		digests[0],
		digests[1],
		"avatar, motion and quiet settings leave the simulation bit-identical"
	)
	assert_eq(
		PlayScreen.power_status(0),
		"Waiting for power — link a catcher's harvest to wind it.",
		"an empty reserve says what it needs"
	)
	assert_eq(
		PlayScreen.power_status(PlayScreen.RESERVE_CAPACITY_UJ), "Fully wound", "a full one says so"
	)
	assert_eq(PlayScreen.power_status(10), "Holding work", "and in between")


## Fault injection: storage that refuses every write.
class RefusingLibrary:
	extends ProjectLibrary

	func save_project(_id: String, _bytes: PackedByteArray, _now_unix: int) -> bool:
		return false


func test_construction_needs_a_pause() -> void:
	var app := _app()
	await await_frames(1)
	app.home.create_world(PugoIds.TEMPLATE_BLANK, "Edits")
	app.play.toggle_run()
	app.play.choose_tool(PugoIds.KIND_BUTTON)
	app.play.board.empty_tapped.emit(Vector2i(0, 36))
	assert_eq(
		(app.play.run.project.describe()["parts"] as Array).size(), 2, "running: nothing placed"
	)
	app.play.confirm_pause()
	assert_false(app.play.run.is_running(), "paused")
	assert_eq(app.play.placing, PugoIds.KIND_BUTTON, "the chosen part is still in hand")
	app.play.board.empty_tapped.emit(Vector2i(0, 36))
	assert_eq((app.play.run.project.describe()["parts"] as Array).size(), 3, "paused: placed")
	assert_true(app.play.board.is_settling(), "the new Component's housing settles into place")
	_frames(app, 5)
	assert_eq(app.play.run.session.tick(), 0, "a paused world does not progress")
	app.play.toggle_run()
	_frames(app, 2)
	assert_eq(app.play.run.session.tick(), 120, "resumed")
	assert_false(app.play.has_method("confirm_reset"), "a Project offers no reset (RUN-001)")
	for node: Node in app.play.find_children("*", "Button", true, false):
		assert_false(
			(node as Button).text in ["Reset", "Start fresh"],
			"no control returns the run to its start (%s)" % (node as Button).text
		)
	app.free()


func test_a_damaged_world_continues_as_a_new_world() -> void:
	var app := _app()
	await await_frames(1)
	var id := app.home.create_world(PugoIds.TEMPLATE_STARTER, "")
	app.play.toggle_run()
	_frames(app, 2)
	app.play.save_now()
	var design := app.play.run.project.digest()
	var generation := ROOT + "/" + id + "/" + ProjectLibrary.GENERATION_FILE
	assert_true(FileAccess.file_exists(generation), "the run was saved")
	for path: String in [generation, generation + ProjectLibrary.BACKUP_SUFFIX]:
		if FileAccess.file_exists(path):
			var file := FileAccess.open(path, FileAccess.READ_WRITE)
			file.seek(10)
			file.store_8(file.get_8() ^ 0xFF)
			file.close()
	assert_true(app.play.open_project(id), "the construction still opens")
	assert_true(app.play.run.is_protected(), "the saved run cannot resume")
	app.play.toggle_run()
	assert_false(app.play.run.is_running(), "Start never rebuilds the lost run")
	var copy := app.play.continue_as_new_world()
	assert_true(copy != "" and copy != id, "the design continues as a new world")
	assert_eq(app.play.run.project_id, copy, "the new world is open")
	assert_eq(app.play.run.project.digest(), design, "with the same construction")
	assert_false(
		app.play.run.is_protected() or app.play.run.started, "its own run, waiting for Start"
	)
	assert_eq(app.library.list().size(), 2, "the damaged world stays until the player deletes it")
	assert_true(
		FileAccess.file_exists(generation + ProjectLibrary.DAMAGED_SUFFIX), "damaged files are kept"
	)
	app.free()


func test_hello_pugo_completes_and_is_kept() -> void:
	var app := _app()
	await await_frames(1)
	app.start_lesson(PugoIds.LESSON_HELLO_PUGO)
	assert_true(
		app.play.is_lesson() and app.play.run.is_running(), "an isolated running lesson world"
	)
	assert_eq(app.play.lesson.text["goal"], "Give it a little tap.", "the goal")
	_frames(app, 3)
	assert_false(app.play.lesson.lesson.is_complete(), "watching alone is not the goal")
	app.play.board.part_tapped.emit(_part_of(app, PugoIds.KIND_BUTTON))
	_frames(app, 20)
	assert_true(app.play.lesson.lesson.is_complete(), "a real tap and a real journey")
	var shown := _texts(app.play)
	assert_true(
		shown.count("✓ Tap the button so the counter goes up.") == 1, "the tap objective is ticked"
	)
	assert_true(
		shown.count("✓ Watch an egg land safely in the catcher.") == 1,
		"the journey objective is ticked"
	)
	assert_true(
		shown.count("Pressed 1 times") == 0 and shown.has("Pressed 1 time"),
		"the inspector shows the press"
	)
	assert_true(app.play.lesson.is_completed("L01"), "recorded")
	var kept := app.play.keep_lesson_world()
	assert_ne(kept, "", "kept as a Project")
	assert_eq(app.library.list().size(), 1, "in the library")
	assert_eq(app.library.active_project(), "", "lessons never become the active run")
	app.free()


func test_live_reset_knob_zeroes_only_the_register() -> void:
	var app := _app()
	await await_frames(1)
	app.home.create_world(PugoIds.TEMPLATE_CLICKER, "Tally")
	app.play.toggle_run()
	var counter := _part_of(app, PugoIds.KIND_COUNTER)
	for _press: int in 3:
		app.play.board.part_tapped.emit(counter)
		_frames(app, 1)
	assert_eq(_value(app, counter), 3, "three presses on the top button")
	app.play.board.knob_turned.emit(counter)
	_frames(app, 1)
	var state: PackedInt64Array = app.play.board.part_states[counter]
	assert_eq(int(state[PugoIds.PART_VALUE]), 0, "the turn zeroes the register, no confirmation")
	assert_eq(int(state[PugoIds.PART_LIFETIME]), 3, "lifetime survives a local reset")
	assert_true(app.play.run.is_running(), "the run itself never stopped")
	assert_eq(app.play.run.watermark(), 4, "presses and the turn are all journaled")
	app.free()


func test_lesson_banner_has_one_character() -> void:
	var app := _app()
	await await_frames(1)
	app.start_lesson(PugoIds.LESSON_HELLO_PUGO)
	var shown := _texts(app.play)
	assert_true(shown.has("Pugo"), "Pugo opens the device introduction")
	assert_false(
		shown.has("Narrator") or shown.has("Editor"), "no narrator or editor character label"
	)
	app.play.show_next_message()
	app.play.board.part_tapped.emit(_part_of(app, PugoIds.KIND_BUTTON))
	_frames(app, 20)
	assert_true(app.play.lesson.lesson.is_complete(), "the lesson completes with narrative on")
	assert_true(app.play.narrative.history.size() >= 2, "beats played from committed events")
	app.free()
	# Narrative off: the same actions complete the same lesson.
	DirAccess.remove_absolute(RECORDS)
	var quiet := _app()
	await await_frames(1)
	quiet.play.narrative.narrative_enabled = false
	quiet.start_lesson(PugoIds.LESSON_HELLO_PUGO)
	quiet.play.board.part_tapped.emit(_part_of(quiet, PugoIds.KIND_BUTTON))
	_frames(quiet, 20)
	assert_true(quiet.play.lesson.lesson.is_complete(), "narrative off changes no outcome")
	for message: NarrativeMessage in quiet.play.narrative.history:
		assert_eq(
			message.speaker, NarrativeDirector.GAME, "only the game's own text with narrative off"
		)
	quiet.free()


static func _texts(screen: Control) -> PackedStringArray:
	var texts := PackedStringArray()
	for label: Node in screen.find_children("*", "Label", true, false):
		if not label.is_queued_for_deletion():
			texts.append((label as Label).text)
	return texts


static func _wipe(path: String) -> void:
	var dir := DirAccess.open(path)
	if dir == null:
		return
	for sub: String in dir.get_directories():
		_wipe(path + "/" + sub)
	for file: String in dir.get_files():
		DirAccess.remove_absolute(path + "/" + file)
	DirAccess.remove_absolute(path)
