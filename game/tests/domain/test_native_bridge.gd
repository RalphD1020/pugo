extends TestCase

## The GDExtension bridge runs the real core inside Godot: editor algebra,
## sessions, checkpoints and lessons, with the same bits as the core's own
## native and Wasm builds (DET-001).
##
## See also: /game/native/src, /core/tests/main.cpp (parity digests)

## core/tests/main.cpp "starter_600_ticks": native and Wasm print this digest.
const STARTER_600_TICKS := "1fd68ff5c0fb9ce8049d25e38ded040bb9099a7ffa55f32a748ad1df7da33e4f"


func _init() -> void:
	suite_name = "NATIVE-BRIDGE"


func test_templates_describe_a_valid_board() -> void:
	var project := PugoProject.new()
	project.create_from_template(PugoIds.TEMPLATE_STARTER, "Starter")
	var described: Dictionary = project.describe()
	assert_eq(described["name"], "Starter", "name crosses the bridge")
	assert_eq(described["ledge"], 96, "ledge is the 8-macro board top")
	assert_eq(described["floor"], 0, "catcher sits on the board bottom")
	var parts: Array = described["parts"]
	assert_eq(parts.size(), 7, "dropper, catcher, ramp, button, counter, display, reserve")
	assert_eq((parts[0] as Dictionary)["code"], "K40", "Pugo dropper first")
	assert_eq((described["devices"] as Array).size(), 2, "two Devices")


func test_edits_validate_and_undo() -> void:
	var project := PugoProject.new()
	project.create_from_template(PugoIds.TEMPLATE_BLANK, "Edits")
	var place := {"kind": PugoIds.EDIT_PLACE, "part_kind": PugoIds.KIND_BUTTON, "x": 0, "y": 40}
	assert_eq(
		project.check_edit({"kind": PugoIds.EDIT_PLACE, "part_kind": 99}),
		PugoIds.REASON_MALFORMED,
		"unknown kinds stop at the bridge"
	)
	assert_eq(
		project.apply_edit({"kind": 77})["reason"],
		PugoIds.REASON_MALFORMED,
		"unknown edits stop at the bridge"
	)
	assert_eq(project.check_edit(place), PugoIds.REASON_OK, "ghost check accepts")
	assert_eq(project.revision(), 0, "a check never commits")
	var result: Dictionary = project.apply_edit(place)
	assert_eq(result["reason"], PugoIds.REASON_OK, "placed")
	assert_eq(result["created"], 3, "next stable id")
	assert_eq(project.check_edit(place), PugoIds.REASON_OVERLAP, "the same spot is now taken")
	var below := {"kind": PugoIds.EDIT_MOVE, "target": 2, "x": 30, "y": 80}
	assert_eq(
		project.apply_edit(below)["reason"],
		PugoIds.REASON_CATCHER_TOO_HIGH,
		"floor stays under the ledge"
	)
	assert_true(project.can_undo(), "history")
	assert_eq(project.undo(), PugoIds.REASON_OK, "undo")
	assert_eq((project.describe()["parts"] as Array).size(), 2, "back to blank")
	assert_eq(project.redo(), PugoIds.REASON_OK, "redo")
	assert_false(project.can_redo(), "redo consumed")
	project.set_run_active(true)
	assert_true(project.is_run_active(), "running")
	assert_eq(
		project.check_edit(place), PugoIds.REASON_RUN_ACTIVE, "no construction ghost while running"
	)
	assert_eq(
		project.apply_edit(place)["reason"],
		PugoIds.REASON_RUN_ACTIVE,
		"construction locked while running"
	)
	project.set_run_active(false)


func test_bytes_round_trip_and_reject_garbage() -> void:
	var project := PugoProject.new()
	project.create_from_template(PugoIds.TEMPLATE_JOURNEY, "Bytes")
	var bytes := project.to_bytes()
	var copy := PugoProject.new()
	assert_eq(copy.load_bytes(bytes), PugoIds.REASON_OK, "loads its own bytes")
	assert_eq(copy.digest(), project.digest(), "same canonical digest")
	assert_ne(copy.load_bytes(PackedByteArray([1, 2, 3])), PugoIds.REASON_OK, "garbage rejected")
	assert_eq(copy.digest(), project.digest(), "a rejected import changes nothing")


func test_footprints_for_previews() -> void:
	var ramp: Dictionary = PugoProject.footprint(PugoIds.KIND_RAMP, {"length": 3, "drop": 4})
	assert_eq(ramp["w"], 36, "three macro cells")
	assert_eq(ramp["h"], 13, "3 × 4 drop plus thickness")
	assert_true(PugoProject.footprint(99, {}).is_empty(), "unknown kind has no footprint")
	assert_eq(
		PugoProject.default_params(PugoIds.KIND_CATCHER)["padded"], true, "catchers start padded"
	)


func test_session_matches_the_core_parity_digest() -> void:
	var project := PugoProject.new()
	project.create_from_template(PugoIds.TEMPLATE_STARTER, "parity")
	var session := PugoSession.new()
	assert_true(session.start(project.to_bytes()), "session starts")
	session.step(600)
	assert_eq(session.tick(), 600, "600 ticks")
	assert_eq(
		session.digest(),
		STARTER_600_TICKS,
		"bridge build computes the same bits as core native and Wasm"
	)
	var stats := session.stats()
	assert_true(stats[PugoIds.STAT_JOURNEYS] >= 1, "journeys counted")
	assert_true(stats[PugoIds.STAT_HARVESTED] > 0, "accepted journeys charge the reserve")


func test_session_streams_and_checkpoints() -> void:
	var project := PugoProject.new()
	project.create_from_template(PugoIds.TEMPLATE_JOURNEY, "stream")
	var session := PugoSession.new()
	session.start(project.to_bytes())
	assert_eq(session.submit(1, PugoIds.PORT_RELEASE), PugoIds.ADMISSION_ACCEPTED, "tap Pugo")
	session.step(30)
	var bodies := session.bodies()
	assert_eq(bodies.size(), PugoIds.BODY_STRIDE, "one egg in flight")
	assert_eq(int(bodies[1]), PugoIds.ROLE_EGG, "it is an egg")
	var events := session.drain_events()
	assert_eq(int(events[PugoIds.EVENT_KIND]), PugoIds.EVENT_RELEASED, "release event")
	assert_eq(session.parts().size(), 3 * PugoIds.PART_STRIDE, "dropper, catcher and ramp packed")
	var saved := session.checkpoint()
	session.step(120)
	var later := session.digest()
	var resumed := PugoSession.new()
	resumed.start(project.to_bytes())
	assert_true(resumed.restore(saved), "checkpoint restores")
	resumed.step(120)
	assert_eq(resumed.digest(), later, "restore + step equals stepping through")
	assert_false(resumed.restore(PackedByteArray([0])), "corrupt checkpoint refused")
	assert_false(PugoSession.new().start(PackedByteArray()), "no project, no session")


func test_unstarted_bridge_objects_answer_safely() -> void:
	var session := PugoSession.new()
	assert_false(session.is_running(), "a new session has not started")
	session.step(10)
	assert_eq(session.tick(), 0, "stepping an unstarted session does nothing")
	assert_eq(
		session.submit(1, PugoIds.PORT_RELEASE),
		PugoIds.ADMISSION_NOT_MANUAL,
		"input before start is refused, not applied"
	)
	assert_true(session.bodies().is_empty(), "no bodies")
	assert_true(session.parts().is_empty(), "no parts")
	assert_true(session.spills().is_empty(), "no spills")
	assert_true(session.drain_events().is_empty(), "no events")
	assert_eq(session.digest(), "", "no state, no digest")
	assert_false(session.restore(PackedByteArray([1, 2, 3])), "nothing to restore into")
	assert_eq(session.adopt(null), 0, "nothing to adopt into")
	var project := PugoProject.new()
	project.create_from_template(PugoIds.TEMPLATE_JOURNEY, "ports")
	assert_true(session.start(project.to_bytes()), "now it starts")
	assert_eq(session.adopt(PugoSession.new()), 0, "an unstarted predecessor carries nothing")
	assert_eq(
		session.submit(1, -1),
		PugoIds.ADMISSION_NOT_MANUAL,
		"an out-of-range port from the boundary is refused"
	)
	var lesson := PugoLesson.new()
	assert_eq(lesson.code(), "", "an unloaded lesson has no code")
	assert_false(lesson.observe(PackedInt64Array([0, 1, 2])), "and observes nothing")


func test_the_bridge_refuses_malformed_boundary_input() -> void:
	var project := PugoProject.new()
	project.create_from_template(PugoIds.TEMPLATE_BLANK, "boundary")
	var before := project.digest()
	var malformed: Array[Dictionary] = [
		{"kind": -1},
		{"kind": 256},
		{"kind": PugoIds.EDIT_PLACE, "part_kind": -1},
		{"kind": PugoIds.EDIT_PLACE, "part_kind": 256},
		{"kind": PugoIds.EDIT_PLACE, "part_kind": 250},
		{"kind": PugoIds.EDIT_ADD_LINK, "from_port": -1},
		{"kind": PugoIds.EDIT_ADD_LINK, "from_port": 99},
		{"kind": PugoIds.EDIT_ADD_LINK, "to_port": -1},
		{"kind": PugoIds.EDIT_ADD_LINK, "to_port": 99},
		{"kind": PugoIds.EDIT_CREATE_DEVICE, "function": -1},
		{"kind": PugoIds.EDIT_CREATE_DEVICE, "function": 256},
		{"kind": PugoIds.EDIT_CREATE_DEVICE, "function": 200},
	]
	for edit in malformed:
		assert_eq(
			project.apply_edit(edit)["reason"], PugoIds.REASON_MALFORMED, "refused: %s" % edit
		)
	assert_eq(project.digest(), before, "no malformed edit changed the board")
	var clamped := PugoProject.new()
	clamped.create_from_template(-1, "boundary")
	assert_eq(clamped.digest(), before, "a negative template id falls back to the blank board")
	clamped.create_from_template(99, "boundary")
	assert_eq(clamped.digest(), before, "an unknown template id falls back to the blank board")
	var session := PugoSession.new()
	assert_true(session.checkpoint().is_empty(), "an unstarted session has no checkpoint")
	session.start(project.to_bytes())
	assert_eq(
		session.submit(1, 99), PugoIds.ADMISSION_NOT_MANUAL, "a port past the last is refused"
	)
	assert_eq(session.adopt(null), 0, "a missing predecessor carries nothing")
	session.step(-3)
	session.step(0)
	assert_eq(session.tick(), 0, "zero or negative ticks never move time")
	session.step(5000)
	assert_eq(session.tick(), 600, "one call advances at most 600 ticks (10 s)")
	var lesson := PugoLesson.new()
	assert_true(lesson.scenario().is_empty(), "an unloaded lesson has no scenario")
	assert_eq(lesson.objective_count(), 0, "or objectives")
	assert_true(lesson.objective(0).is_empty(), "so no objective 0")
	assert_false(lesson.is_complete(), "and it is not complete")
	lesson.load(PugoIds.LESSON_HELLO_PUGO)
	assert_true(lesson.objective(-1).is_empty(), "a negative index is out of range")


func test_a_broken_egg_spills_through_the_bridge() -> void:
	# core/tests/test_session.cpp BreakingProject: a bare catcher straight under
	# the mouth is a ~25 cm fall onto a hard face, which cracks the egg.
	var project := PugoProject.new()
	project.create_from_template(PugoIds.TEMPLATE_BLANK, "spill")
	var catcher: Dictionary = {}
	var dropper := 0
	for part: Dictionary in project.describe()["parts"]:
		if int(part["kind"]) == PugoIds.KIND_CATCHER:
			catcher = part
		elif int(part["kind"]) == PugoIds.KIND_DROPPER:
			dropper = int(part["id"])
	assert_true(not catcher.is_empty() and dropper > 0, "a blank board has a dropper and catcher")
	var params: Dictionary = (catcher["params"] as Dictionary).duplicate()
	params["padded"] = false
	assert_eq(
		(
			project
			. apply_edit(
				{"kind": PugoIds.EDIT_PARAMS, "target": int(catcher["id"]), "params": params}
			)["reason"]
		),
		PugoIds.REASON_OK,
		"the catcher loses its padding"
	)
	var session := PugoSession.new()
	session.start(project.to_bytes())
	session.submit(dropper, PugoIds.PORT_RELEASE)
	var spills := PackedFloat64Array()
	for _second in 10:
		session.step(60)
		spills = session.spills()
		if not spills.is_empty():
			break
	assert_eq(spills.size(), PugoIds.SPILL_STRIDE, "one broken egg is reported as one spill")
	assert_true(spills[5] > 0.0, "the spill is still drying, not already gone")


func test_device_edits_carry_label_members_and_function() -> void:
	var project := PugoProject.new()
	project.create_from_template(PugoIds.TEMPLATE_JOURNEY, "devices")
	for device: Dictionary in project.describe()["devices"]:
		project.apply_edit({"kind": PugoIds.EDIT_DISSOLVE_DEVICE, "target": int(device["id"])})
	var members: Array[int] = []
	for part: Dictionary in project.describe()["parts"]:
		if int(part["kind"]) in [PugoIds.KIND_DROPPER, PugoIds.KIND_CATCHER]:
			members.append(int(part["id"]))
	assert_eq(members.size(), 2, "a dropper and a catcher to assemble")
	assert_true(project.describe()["devices"].is_empty(), "no Device yet")
	var result: Dictionary = (
		project
		. apply_edit(
			{
				"kind": PugoIds.EDIT_CREATE_DEVICE,
				"label": "Morning run",
				"members": members,
				"function": PugoIds.DEVICE_JOURNEY,
			}
		)
	)
	assert_eq(result["reason"], PugoIds.REASON_OK, "a qualified Journey is created")
	var device: Dictionary = project.describe()["devices"][0]
	assert_eq(device["label"], "Morning run", "the label crosses the bridge as UTF-8")
	assert_eq(device["function"], PugoIds.DEVICE_JOURNEY, "the declared function is kept")
	members.sort()
	var described: Array = device["members"]
	described.sort()
	assert_eq(described, members, "every member crosses the bridge")


func test_lesson_bridge() -> void:
	var lesson := PugoLesson.new()
	assert_false(lesson.load(99), "unknown lesson")
	assert_true(lesson.load(PugoIds.LESSON_HELLO_PUGO), "L01 loads")
	assert_eq(lesson.code(), "L01", "lesson code")
	assert_eq(lesson.objective_count(), 2, "a tap and a journey")
	assert_eq((lesson.objective(0) as Dictionary)["progress"], 0, "not yet")
	assert_true(lesson.objective(5).is_empty(), "out of range")
	assert_false(lesson.is_complete(), "incomplete")
	var session := PugoSession.new()
	session.start(lesson.scenario())
	var button := 0
	for part: Dictionary in _parts_of(lesson.scenario()):
		if int(part["kind"]) == PugoIds.KIND_BUTTON:
			button = int(part["id"])
	session.submit(button, PugoIds.PORT_PRESSED)
	var completed := false
	for _second in 20:
		session.step(60)
		completed = completed or lesson.observe(session.drain_events())
	assert_true(completed and lesson.is_complete(), "a real tap and journey complete L01")


func test_ledger_counts_only_active_time() -> void:
	var ledger := PugoLedger.new()
	ledger.start(0)
	assert_eq(ledger.target_tick(2_000_000), 120, "two seconds at 60 Hz")
	ledger.pause(2_000_000)
	assert_eq(ledger.target_tick(9_000_000), 120, "paused time never counts")
	var copy := PugoLedger.new()
	assert_true(copy.load_bytes(ledger.to_bytes()), "ledger round-trips")
	assert_false(copy.is_active(), "still paused")
	assert_false(copy.load_bytes(PackedByteArray([1])), "truncated ledger refused")


static func _parts_of(bytes: PackedByteArray) -> Array:
	var project := PugoProject.new()
	project.load_bytes(bytes)
	return project.describe()["parts"]
