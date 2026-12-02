extends TestCase

## Non-visual behavior of presentation and screens: board geometry and hit
## testing, Pugo's cue-to-clip mapping, sound lookup, world codes and the
## Discovery Book. Layout and look are reviewed by hand.
##
## See also: /game/src/presentation, /game/src/app

const ROOT := "user://test_presentation_library"


func _init() -> void:
	suite_name = "PRESENTATION-LOGIC"


func test_board_geometry_fits_and_round_trips() -> void:
	var cells := BoardView.board_cells({"board_width": 8, "board_height": 8})
	assert_eq(cells, Vector2(96, 96), "8×8 macro cells")
	var fitted := BoardView.fit(cells, Vector2(1240, 1220))
	assert_near(fitted.scale, 10.0, 1e-9, "fits board plus shelf and margins")
	assert_eq(
		BoardView.snap_cell(Vector2(13.9, 40.2)), Vector2i(12, 36), "snaps to half macro cells"
	)
	var board := BoardView.new()
	board.size = Vector2(1240, 1220)
	(Engine.get_main_loop() as SceneTree).root.add_child(board)
	var project := PugoProject.new()
	project.create_from_template(PugoIds.TEMPLATE_CLICKER, "Board")
	board.show_project(project.describe())
	var pixel := board.to_pixels(Vector2(30, 45))
	assert_near(board.cell_at(pixel).x, 30.0, 1e-6, "x round-trips")
	assert_near(board.cell_at(pixel).y, 45.0, 1e-6, "y round-trips")
	var button := 0
	for entry: Dictionary in project.describe()["parts"]:
		if int(entry["kind"]) == PugoIds.KIND_BUTTON:
			button = int(entry["id"])
	assert_eq(board.part_at(Vector2(90, 46)), button, "a tap on the button finds it")
	assert_eq(board.part_at(Vector2(5, 80)), 0, "empty space finds nothing")
	assert_eq(board.part_info(button)["code"], "K29", "part details")
	assert_true(board.part_info(999).is_empty(), "unknown part")
	board.free()


func test_housing_opens_at_integration_points() -> void:
	# A counter: Increment and Reset on the left, Count on the right, Power below.
	var openings := PackedInt32Array([1, 0, 2, 0, 3, 1, 10, 2])
	var segments := BoardView.housing_segments(Vector2(24, 12), openings)
	assert_eq(segments.size(), 8, "one more segment than openings on every edge, plus a closed top")
	var gaps := 0.0
	var perimeter := 2.0 * (22.0 + 10.0)
	for segment: PackedVector2Array in segments:
		gaps += segment[0].distance_to(segment[1])
	assert_near(
		perimeter - gaps,
		4.0 * BoardView.OPENING_CELLS,
		1e-6,
		"four openings, each one opening wide"
	)
	assert_eq(
		BoardView.housing_segments(Vector2(12, 12), PackedInt32Array()).size(),
		4,
		"no ports: a closed frame"
	)
	var board := BoardView.new()
	(Engine.get_main_loop() as SceneTree).root.add_child(board)
	var project := PugoProject.new()
	project.create_from_template(PugoIds.TEMPLATE_STARTER, "Housed")
	board.show_project(project.describe())
	var housed := 0
	for entry: Dictionary in project.describe()["parts"]:
		housed += 1 if bool(entry["housed"]) else 0
		assert_eq(
			board.has_housing(int(entry["id"])),
			bool(entry["housed"]),
			"%s housing follows the catalog" % entry["code"]
		)
	assert_eq(housed, 4, "button, counter, display and reserve arrive housed")
	assert_false(board.is_settling(), "loading a world never animates housings")
	board.show_project(project.describe(), true)
	assert_false(board.is_settling(), "an unchanged construction does not settle again")
	board.free()


func test_motion_comes_from_canonical_timing() -> void:
	var state := PackedInt64Array()
	state.resize(PugoIds.PART_STRIDE)
	state[PugoIds.PART_REARM] = PugoIds.INDEX_TICKS
	state[PugoIds.PART_SINCE] = -1
	assert_eq(BoardView.rearm_fraction(state), 1.0, "just indexed: pawl fully lifted")
	assert_eq(BoardView.press_depth(state), 0.0, "never pressed: at rest")
	state[PugoIds.PART_REARM] = 0
	state[PugoIds.PART_SINCE] = 0
	assert_eq(BoardView.rearm_fraction(state), 0.0, "rearmed")
	assert_eq(BoardView.press_depth(state), 1.0, "the committed press, fully down")
	state[PugoIds.PART_SINCE] = BoardView.PRESS_TICKS
	assert_eq(BoardView.press_depth(state), 0.0, "back up after the short stroke")
	assert_eq(BoardView.rearm_fraction(PackedInt64Array()), 0.0, "no state, no motion")


func test_pugo_performs_every_director_cue() -> void:
	var pugo := PugoPresenter.new()
	(Engine.get_main_loop() as SceneTree).root.add_child(pugo)
	assert_true(pugo.player.has_animation(PugoPresenter.IDLE), "an idle breathing loop")
	for cue: StringName in PresentationDirector.TIER:
		assert_true(pugo.player.has_animation(cue), "a clip for %s" % cue)
	assert_eq(pugo.release_point.get_parent(), pugo, "release point outside the animated pivot")
	assert_false(pugo.perform(&"tap_dance"), "unknown cues are ignored")
	assert_true(pugo.perform(PresentationDirector.SURPRISE), "surprise plays")
	assert_eq(pugo.player.current_animation, String(PresentationDirector.SURPRISE), "the clip runs")
	assert_eq(pugo.symbol.kind, "exclaim", "with its expression mark")
	pugo.player.advance(1.0)
	assert_eq(
		pugo.player.current_animation,
		String(PresentationDirector.PROFESSIONAL_RESET),
		"then the professional reset"
	)
	pugo.player.advance(1.0)
	assert_eq(pugo.player.current_animation, String(PugoPresenter.IDLE), "then back to idle")
	assert_eq(pugo.symbol.kind, "", "and the mark clears")
	var standard := _peak_rotation(pugo.player.get_animation(PresentationDirector.MASTER_TRAPPED))
	pugo.set_motion(AvatarProfile.Motion.GENTLE)
	assert_near(
		_peak_rotation(pugo.player.get_animation(PresentationDirector.MASTER_TRAPPED)),
		standard * 0.5,
		1e-6,
		"gentle halves the motion"
	)
	pugo.set_motion(AvatarProfile.Motion.MINIMAL)
	assert_near(
		_peak_rotation(pugo.player.get_animation(PresentationDirector.MASTER_TRAPPED)),
		0.0,
		1e-9,
		"minimal keeps a still pose"
	)
	pugo.perform(PresentationDirector.MASTER_TRAPPED)
	assert_eq(pugo.symbol.kind, "question", "minimal still shows the expression")
	var appearance: Array[String] = [
		"pugo.head.safety_helmet",
		"pugo.face.executive_spectacles",
		"pugo.neck.tiny_bow_tie",
		"pugo.chest.omelette_badge",
		"pugo.chest.recruit_ribbon",
		"pugo.chest.golden_lapel_pin",
		"unknown"
	]
	pugo.set_appearance(appearance)
	assert_eq(pugo.accessories.get_parent(), pugo.pivot, "accessories follow Pugo's motion")
	var release_at := pugo.release_point.global_position
	pugo.set_avatar_visible(false)
	assert_false(pugo.pivot.visible, "the avatar can be hidden")
	assert_eq(
		pugo.release_point.global_position, release_at, "without moving the canonical release point"
	)
	await await_frames(1)
	assert_eq(
		PugoPresenter.socket(Vector2(0.5, 1.0), Vector2(512, 512)),
		Vector2.ZERO,
		"sockets are measured from the feet"
	)
	pugo.free()


static func _peak_rotation(clip: Animation) -> float:
	var track := clip.find_track(NodePath("VisualPivot:rotation"), Animation.TYPE_VALUE)
	var peak := 0.0
	for key: int in clip.track_get_key_count(track):
		peak = maxf(peak, absf(float(clip.track_get_key_value(track, key))))
	return peak


func test_missing_sounds_are_silence() -> void:
	var player := CuePlayer.new()
	(Engine.get_main_loop() as SceneTree).root.add_child(player)
	assert_eq(player.stream_for(&"no_such_cue"), null, "no file, no stream")
	assert_false(player.play(&"no_such_cue"), "silence, not an error")
	for cue: StringName in FeedbackRouter.PRIORITY:
		assert_true(player.stream_for(cue) != null, "an original sound for %s" % cue)
	assert_true(player.play(FeedbackRouter.CUE_PRESS), "plays on the voice pool")
	player.free()


func test_world_codes_export_and_import() -> void:
	var library := ProjectLibrary.new(ROOT)
	for entry: Dictionary in library.list():
		library.delete_project(str(entry["id"]))
	var home := HomeScreen.new(library)
	(Engine.get_main_loop() as SceneTree).root.add_child(home)
	var id := home.create_world(PugoIds.TEMPLATE_JOURNEY, "Shared")
	var code := home.export_code(id)
	var copy := home.import_code(code)
	assert_ne(copy, "", "a code imports")
	assert_eq(library.load_project(copy), library.load_project(id), "byte-identical world")
	assert_eq(home.import_code("not a world"), "", "garbage is refused")
	home.free()


func test_discovery_book_lists_every_lesson() -> void:
	assert_eq(LessonsScreen.BOOK.size(), 13, "L01–L13")
	assert_true(LessonsScreen.AVAILABLE.has("L01"), "L01 is playable")
	assert_false(LessonsScreen.AVAILABLE.has("L02"), "later lessons wait for their qualification")
	assert_eq(PlayScreen.KIND_NAMES[PugoIds.KIND_DROPPER], "Pugo", "friendly names")
