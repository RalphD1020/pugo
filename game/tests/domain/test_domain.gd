extends TestCase

## Functional (non-UI) behavior of the GDScript domain layer: the local
## library, the one active world, the lesson runner, feedback selection and the
## stub service ports.
##
## See also: /game/src/domain

const ROOT := "user://test_library"
const SECOND := 1_000_000


func _init() -> void:
	suite_name = "DOMAIN"


func _library() -> ProjectLibrary:
	_wipe(ROOT)
	return ProjectLibrary.new(ROOT)


func _template(template_id: int, name: String) -> PackedByteArray:
	var project := PugoProject.new()
	project.create_from_template(template_id, name)
	return project.to_bytes()


func test_library_saves_lists_imports_and_recovers() -> void:
	var library := _library()
	var id := library.create(_template(PugoIds.TEMPLATE_CLICKER, "Clicker"), 10)
	assert_eq(id, "p1", "first stable id")
	assert_eq(library.create(PackedByteArray([1, 2]), 11), "", "garbage is refused")
	var imported := library.import_bytes(_template(PugoIds.TEMPLATE_JOURNEY, "Journey"), 12)
	var listed := library.list()
	assert_eq(listed.size(), 2, "two Projects")
	assert_eq(listed[0]["id"], imported, "newest first")
	assert_eq(listed[1]["name"], "Clicker", "names from the canonical document")
	# A damaged main copy falls back to the backup generation.
	library.save_project(id, _template(PugoIds.TEMPLATE_CLICKER, "Clicker v2"), 13)
	var file := FileAccess.open(
		ROOT + "/" + id + "/" + ProjectLibrary.PROJECT_FILE, FileAccess.WRITE
	)
	file.store_buffer(PackedByteArray([0, 0, 0]))
	file.close()
	var recovered := PugoProject.new()
	assert_eq(recovered.load_bytes(library.load_project(id)), PugoIds.REASON_OK, "backup restores")
	assert_eq(recovered.describe()["name"], "Clicker", "the last good generation")
	assert_false(
		library.save_project(id, PackedByteArray([9]), 14), "invalid bytes never overwrite"
	)
	library.set_active_project(id)
	assert_eq(library.active_project(), id, "one active world recorded")
	library.delete_project(id)
	assert_eq(library.active_project(), "", "deleting the active Project clears the record")
	assert_eq(library.list().size(), 1, "deleted")
	assert_true(library.load_project(id).is_empty(), "nothing left to load")


func test_active_run_progresses_only_while_running() -> void:
	var world := ActiveRun.new()
	assert_true(
		world.open("p1", {"project": _template(PugoIds.TEMPLATE_STARTER, "World")}), "opens"
	)
	assert_false(world.started, "a new world waits for Start")
	world.start(0)
	assert_eq(world.backlog(2 * SECOND), 120, "two seconds owed at 60 Hz")
	world.advance(2 * SECOND)
	assert_eq(world.session.tick(), 120, "caught up")
	# Away for a minute: catch-up is bounded per call, never one huge step.
	world.advance(62 * SECOND)
	assert_eq(world.session.tick(), 120 + ActiveRun.MAX_TICKS_PER_CALL, "bounded chunk")
	assert_true(world.backlog(62 * SECOND) > 0, "still catching up")
	world.pause(62 * SECOND)
	var frozen := world.backlog(1000 * SECOND)
	assert_eq(world.backlog(5000 * SECOND), frozen, "paused time never accrues")


func test_construction_is_locked_while_running() -> void:
	var world := ActiveRun.new()
	world.open("p1", {"project": _template(PugoIds.TEMPLATE_STARTER, "World")})
	world.start(0)
	world.advance(10 * SECOND)
	var counter := 0
	for part: Dictionary in world.project.describe()["parts"]:
		if int(part["kind"]) == PugoIds.KIND_COUNTER:
			counter = int(part["id"])
	var count_before := _part_value(world, counter)
	var upgrade := {"kind": PugoIds.EDIT_PARAMS, "target": counter, "params": {"step": 5}}
	assert_eq(world.edit(upgrade)["reason"], PugoIds.REASON_RUN_ACTIVE, "running: edit refused")
	world.pause(10 * SECOND)
	assert_eq(world.edit(upgrade)["reason"], PugoIds.REASON_OK, "paused: upgrade accepted")
	var upgraded: Dictionary = {}
	for part: Dictionary in world.project.describe()["parts"]:
		if int(part["id"]) == counter:
			upgraded = part["params"]
	assert_eq(int(upgraded["step"]), 5, "the upgrade really changed the step")
	assert_eq(world.session.tick(), 600, "same world after the upgrade")
	assert_eq(_part_value(world, counter), count_before, "the count survives the upgrade")
	world.resume(20 * SECOND)
	assert_true(world.is_running(), "resumed")
	assert_false(world.has_method("reset"), "a Project's run is never reset (RUN-001)")


func _save(library: ProjectLibrary, id: String, world: ActiveRun) -> void:
	library.save_world(
		id, world.project.to_bytes(), world.session.checkpoint(), world.ledger.to_bytes(), 2
	)


func _damage(path: String) -> void:
	var file := FileAccess.open(path, FileAccess.READ_WRITE)
	file.seek(10)
	file.store_8(file.get_8() ^ 0xFF)
	file.close()


func test_active_run_survives_save_and_reopen() -> void:
	var library := _library()
	var id := library.create(_template(PugoIds.TEMPLATE_STARTER, "World"), 1)
	assert_eq(library.load_world(id)["recovery"], ProjectLibrary.Recovery.NONE, "never ran")
	var world := ActiveRun.new()
	world.open(id, library.load_world(id))
	world.start(0)
	world.advance(5 * SECOND)
	_save(library, id, world)
	var digest := world.session.digest()
	var loaded := library.load_world(id)
	assert_eq(loaded["recovery"], ProjectLibrary.Recovery.CURRENT, "the latest generation")
	assert_eq(loaded["generation"], 1, "first generation")
	var reopened := ActiveRun.new()
	assert_true(reopened.open(id, loaded), "reopens")
	assert_true(reopened.is_running() and reopened.started, "still the active run")
	assert_eq(reopened.session.digest(), digest, "exact state restored")
	assert_eq(reopened.backlog(15 * SECOND), 600, "time while closed is owed")
	library.clear_world(id)
	assert_eq(library.load_world(id)["recovery"], ProjectLibrary.Recovery.NONE, "world cleared")


func test_damaged_generations_recover_or_stay_protected() -> void:
	var library := _library()
	var id := library.create(_template(PugoIds.TEMPLATE_STARTER, "World"), 1)
	var world := ActiveRun.new()
	world.open(id, library.load_world(id))
	world.start(0)
	world.advance(5 * SECOND)
	_save(library, id, world)
	var older := world.session.digest()
	world.advance(10 * SECOND)
	_save(library, id, world)
	var path := ROOT + "/" + id + "/" + ProjectLibrary.GENERATION_FILE
	_damage(path)
	var recovered := library.load_world(id)
	assert_eq(recovered["recovery"], ProjectLibrary.Recovery.BACKUP, "the previous generation")
	assert_eq(recovered["generation"], 1, "the older, intact save")
	assert_true(
		FileAccess.file_exists(path + ProjectLibrary.DAMAGED_SUFFIX),
		"the damaged copy is kept aside"
	)
	var reopened := ActiveRun.new()
	reopened.open(id, recovered)
	assert_eq(reopened.session.digest(), older, "resumes exactly from the backup")
	assert_eq(
		library.load_world(id)["recovery"],
		ProjectLibrary.Recovery.CURRENT,
		"the backup became current"
	)
	# Both generations damaged: the construction opens, the run never restarts silently.
	_damage(path)
	_damage(path + ProjectLibrary.BACKUP_SUFFIX)
	var lost := library.load_world(id)
	assert_eq(lost["recovery"], ProjectLibrary.Recovery.DAMAGED, "no valid generation")
	var protected := ActiveRun.new()
	assert_true(protected.open(id, lost), "the construction still opens")
	assert_true(protected.is_protected() and not protected.started, "the saved run is protected")
	protected.resume(20 * SECOND)
	assert_false(protected.is_running(), "Resume cannot restart a damaged run")
	protected.start(20 * SECOND)
	assert_false(protected.is_running(), "a saved run is never rebuilt from tick zero")
	assert_true(protected.is_protected(), "protected until deleted or continued as a new Project")


func test_unrestorable_checkpoint_is_never_a_fresh_run() -> void:
	var world := ActiveRun.new()
	var ledger := PugoLedger.new()
	ledger.start(0)
	var bytes := _template(PugoIds.TEMPLATE_STARTER, "World")
	world.open(
		"p1",
		{"project": bytes, "ledger": ledger.to_bytes(), "checkpoint": PackedByteArray([1, 2, 3])}
	)
	assert_eq(world.recovery, ProjectLibrary.Recovery.DAMAGED, "reported damaged")
	assert_false(world.started or world.is_running(), "not silently restarted")
	var stray := ProjectLibrary.encode_generation(1, bytes, ledger.to_bytes(), PackedByteArray([9]))
	var library := _library()
	var id := library.create(bytes, 1)
	var file := FileAccess.open(
		ROOT + "/" + id + "/" + ProjectLibrary.GENERATION_FILE, FileAccess.WRITE
	)
	file.store_buffer(stray)
	file.close()
	assert_eq(
		library.load_world(id)["recovery"],
		ProjectLibrary.Recovery.DAMAGED,
		"a well-formed generation must still restore"
	)


func test_journal_replays_inputs_after_a_crash() -> void:
	var library := _library()
	var id := library.create(_template(PugoIds.TEMPLATE_CLICKER, "Clicker"), 1)
	var counter := 0
	for part: Dictionary in _describe(_template(PugoIds.TEMPLATE_CLICKER, "Clicker")):
		if int(part["kind"]) == PugoIds.KIND_COUNTER:
			counter = int(part["id"])
	var world := ActiveRun.new()
	world.open(id, library.load_world(id), library)
	world.start(0)
	world.advance(SECOND)
	_save_with_journal(library, id, world)
	# Three presses after the last save, at different ticks, then a crash.
	for press: int in 3:
		assert_eq(
			world.submit(counter, PugoIds.PORT_INCREMENT),
			PugoIds.ADMISSION_ACCEPTED,
			"press %d admitted" % press
		)
		world.advance(SECOND * (press + 2))
	var expected := world.session.digest()
	var reopened := ActiveRun.new()
	var loaded := library.load_world(id)
	assert_eq((loaded["journal"] as Array).size(), 3, "every acknowledged press is in the journal")
	reopened.open(id, loaded, library)
	reopened.advance(SECOND * 4)
	assert_eq(reopened.session.tick(), world.session.tick(), "caught up to the same tick")
	assert_eq(
		reopened.session.digest(), expected, "the crash lost nothing: same state as without it"
	)
	assert_eq(reopened.watermark(), 3, "sequence continues after the replayed presses")
	# A save folds the presses into the checkpoint; nothing replays twice.
	_save_with_journal(library, id, reopened)
	assert_eq(
		(library.load_world(id)["journal"] as Array).size(),
		0,
		"nothing left to replay after a save"
	)
	var again := ActiveRun.new()
	again.open(id, library.load_world(id), library)
	assert_eq(again.session.digest(), reopened.session.digest(), "no duplicate execution")


func test_journal_survives_torn_writes_and_backup_recovery() -> void:
	var library := _library()
	var id := library.create(_template(PugoIds.TEMPLATE_CLICKER, "Clicker"), 1)
	var world := ActiveRun.new()
	world.open(id, library.load_world(id), library)
	world.start(0)
	_save_with_journal(library, id, world)
	world.submit(_counter_id(), PugoIds.PORT_INCREMENT)
	world.advance(SECOND)
	_save_with_journal(library, id, world)
	world.submit(_counter_id(), PugoIds.PORT_INCREMENT)
	world.advance(2 * SECOND)
	var expected := world.session.digest()
	# A torn final record (a crash mid-write) is ignored, never skipped past.
	var path := ROOT + "/" + id + "/" + ProjectLibrary.JOURNAL_FILE
	var file := FileAccess.open(path, FileAccess.READ_WRITE)
	file.seek_end()
	file.store_buffer(PackedByteArray([1, 2, 3, 4, 5]))
	file.close()
	assert_eq(
		library.read_journal(id, world.run_id, 0).size(),
		2,
		"the backup still needs the first press; the torn tail is ignored"
	)
	# Damage the current generation: the backup plus the retained journal rebuild the same state.
	_damage(ROOT + "/" + id + "/" + ProjectLibrary.GENERATION_FILE)
	var recovered := library.load_world(id)
	assert_eq(recovered["recovery"], ProjectLibrary.Recovery.BACKUP, "the older generation")
	var reopened := ActiveRun.new()
	reopened.open(id, recovered, library)
	reopened.advance(2 * SECOND)
	assert_eq(reopened.session.digest(), expected, "backup + journal reconstruct the run")
	assert_eq(
		ProjectLibrary.decode_journal_record(PackedByteArray([0])), {}, "a short record is rejected"
	)


func test_narrative_beats_are_event_driven_and_optional() -> void:
	var path := ROOT + "_narrative.cfg"
	DirAccess.remove_absolute(path)
	var director := NarrativeDirector.new(path)
	assert_eq(director.on_event("lesson_entered"), 1, "a device introduction opens with Pugo alone")
	var first := director.next_message()
	assert_eq(first.speaker, NarrativeDirector.PUGO, "only Pugo carries a name")
	assert_eq(director.next_message(), null, "idle")
	assert_eq(director.on_event("lesson_entered"), 0, "once per profile")
	assert_true(NarrativeDirector.new(path).has_seen("lesson_entered"), "seen beats persist")
	for trigger: String in NarrativeDirector.BEATS:
		for beat: Array in NarrativeDirector.BEATS[trigger]:
			assert_true(
				beat[0] != NarrativeDirector.NARRATION,
				"routine lesson beats carry no narration (%s)" % trigger
			)
	assert_eq(director.on_event("first_count"), 2, "discovery, then Pugo")
	var discovery := director.next_message()
	assert_eq(
		[discovery.speaker, discovery.category],
		[NarrativeDirector.GAME, NarrativeDirector.DISCOVERY],
		"the game explains the mechanism, unattributed"
	)
	assert_eq(
		director.next_message().speaker, NarrativeDirector.PUGO, "Pugo reacts after the explanation"
	)
	assert_eq(director.on_event("egg_broke", true), 0, "catch-up replays nothing")
	assert_eq(
		director.on_event("egg_broke", false, false), 1, "sandbox: only the game's diagnostic"
	)
	assert_eq(
		director.next_message().speaker, NarrativeDirector.GAME, "literal guidance has no speaker"
	)
	director.narrative_enabled = false
	assert_eq(director.on_event("lesson_complete"), 1, "narrative off still confirms the result")
	assert_eq(
		director.next_message().category,
		NarrativeDirector.ACHIEVEMENT,
		"the confirmation is the game's achievement"
	)
	assert_eq(director.history.size(), 5, "history keeps every shown message")
	director.narrative_enabled = true
	for _round: int in 3:
		director.on_event("egg_trapped")
	assert_eq(director.pending(), NarrativeDirector.MAX_QUEUE, "a full banner drops Pugo first")
	var kept: Array[String] = []
	while director.pending() > 0:
		kept.append(director.next_message().category)
	assert_eq(
		kept,
		[NarrativeDirector.DIAGNOSTIC, NarrativeDirector.DIAGNOSTIC, NarrativeDirector.DIAGNOSTIC],
		"every diagnostic survives"
	)
	assert_eq(
		NarrativeDirector.message(NarrativeDirector.NARRATION, "x").speaker,
		NarrativeDirector.GAME,
		"narration is unattributed prose"
	)
	assert_eq(director.on_event("unknown"), 0, "unknown triggers are ignored")


func test_player_statistics_fold_once_and_persist() -> void:
	var path := ROOT + "_player.cfg"
	DirAccess.remove_absolute(path)
	var stats := PlayerStatistics.new(path)
	var events := PackedInt64Array(
		[
			3,
			PugoIds.EVENT_RELEASED,
			1,
			0,
			1,
			9,
			PugoIds.EVENT_ACCEPTED,
			2,
			1,
			1,
			9,
			PugoIds.EVENT_EGGBUCKS_EARNED,
			5,
			1,
			1,
			12,
			PugoIds.EVENT_COUNTED,
			4,
			1,
			PugoIds.ORIGIN_MANUAL,
			12,
			PugoIds.EVENT_EGGBUCKS_EARNED,
			6,
			5,
			PugoIds.ORIGIN_MANUAL,
			14,
			PugoIds.EVENT_FRACTURED,
			0,
			0,
			1,
		]
	)
	assert_eq(stats.fold(0, events, 14), 0, "lessons and ghosts (no run) never contribute")
	assert_eq(stats.fold(77, events, 14), 6, "every committed event of a personal run counts")
	assert_eq(stats.fold(77, events, 14), 0, "replaying the same run counts nothing twice")
	assert_eq(
		[
			stats.value("eggs_released"),
			stats.value("eggs_caught"),
			stats.value("eggs_broken"),
			stats.value("counts")
		],
		[1, 1, 1, 1],
		"fun records from canonical events"
	)
	assert_eq(
		[
			stats.value(PlayerStatistics.EGGBUCKS),
			stats.value(PlayerStatistics.MANUAL_EGGBUCKS),
			stats.value(PlayerStatistics.AUTOMATIC_EGGBUCKS)
		],
		[6, 5, 1],
		"lifetime Eggbucks history split by cause"
	)
	assert_true(stats.flush(), "saved")
	assert_true(stats.flush(), "a clean flush writes nothing")
	var reopened := PlayerStatistics.new(path)
	assert_eq(reopened.value("eggs_caught"), 1, "records survive reopening")
	assert_eq(reopened.fold(77, events, 14), 0, "and so does the run's cursor")
	var playful := reopened.journal()
	var standard := reopened.journal(false)
	assert_eq(playful[0]["value"], 6, "the journal leads with lifetime Eggbucks")
	assert_true(
		playful.any(func(row: Dictionary) -> bool: return row["label"] == "Unscheduled omelettes"),
		"Pugo's labels are presentation"
	)
	assert_true(
		standard.any(func(row: Dictionary) -> bool: return row["label"] == "Eggs broken"),
		"standard labels stay available"
	)
	for offset: int in PlayerStatistics.MAX_CURSORS + 2:
		reopened.fold(1000 + offset, PackedInt64Array(), 1)
	reopened.flush()
	var record := ConfigFile.new()
	record.load(path)
	assert_eq(
		record.get_section_keys(PlayerStatistics.CURSORS).size(),
		PlayerStatistics.MAX_CURSORS,
		"cursor history stays bounded"
	)


func test_analytics_is_allowlisted_consented_and_private() -> void:
	var analytics := ProductAnalytics.new()
	assert_false(
		analytics.record(
			"lesson_started", {"lesson_id": "l01", "replay": false}, "lesson", "client_observation"
		),
		"off until consent"
	)
	assert_eq(analytics.pending.size(), 0, "nothing queued without consent")
	analytics.set_consent(true)
	assert_true(
		analytics.record(
			"lesson_started", {"lesson_id": "l01", "replay": false}, "lesson", "client_observation"
		),
		"an allowlisted event"
	)
	var event: Dictionary = analytics.pending[0]
	assert_eq(
		[event["event"], event["schema_version"], event["context"], event["evidence_source"]],
		["lesson_started", ProductAnalytics.SCHEMA_VERSION, "lesson", "client_observation"],
		"a versioned envelope"
	)
	assert_false(
		analytics.record("little_clicker_press_placed", {}, "lesson", "client_observation"),
		"unknown event names are rejected"
	)
	assert_false(
		analytics.record(
			"lesson_started",
			{"lesson_id": "l01", "player_name": "x"},
			"lesson",
			"client_observation"
		),
		"unknown properties are rejected"
	)
	assert_false(
		analytics.record("lesson_started", {"lesson_id": 1}, "lesson", "client_observation"),
		"wrong types are rejected"
	)
	assert_false(
		analytics.record(
			"project_created",
			{"starter_family": "My Secret Garden"},
			"personal_project",
			"client_observation"
		),
		"free text can never pass as an id"
	)
	assert_false(
		analytics.record("lesson_started", {"lesson_id": "l01"}, "ghost", "client_observation"),
		"ghost and test contexts never export"
	)
	assert_false(
		analytics.record("lesson_started", {"lesson_id": "l01"}, "lesson", "server_verified"),
		"the client cannot claim server verification"
	)
	assert_false(ProductAnalytics.is_catalog_id(""), "empty ids are rejected")
	assert_false(
		ProductAnalytics.is_catalog_id("a".repeat(ProductAnalytics.MAX_ID_LENGTH + 1)),
		"ids are bounded"
	)
	for index: int in ProductAnalytics.MAX_PENDING + 5:
		analytics.record(
			"project_run_started", {"device_count": index}, "personal_project", "client_observation"
		)
	assert_eq(
		analytics.pending.size(), ProductAnalytics.MAX_PENDING, "the local sink stays bounded"
	)
	analytics.set_consent(false)
	assert_eq(analytics.pending.size(), 0, "revoking consent clears pending exports")


func test_presentation_director_arbitrates_by_meaning() -> void:
	var director := PresentationDirector.new()
	var batch := PackedInt64Array(
		[
			10,
			PugoIds.EVENT_RELEASED,
			1,
			1,
			PugoIds.ORIGIN_MANUAL,
			10,
			PugoIds.EVENT_EGGBUCKS_EARNED,
			5,
			1,
			PugoIds.ORIGIN_MANUAL,
			10,
			PugoIds.EVENT_COUNTED,
			4,
			1,
			1,
		]
	)
	assert_eq(
		director.select(batch, 7, false, 0),
		PresentationDirector.RELEASE_EGG,
		"release synchronization outranks a first success"
	)
	assert_eq(director.select(batch, 7, false, 0), &"", "the same ticks never react twice (replay)")
	var later := PackedInt64Array([20, PugoIds.EVENT_EGGBUCKS_EARNED, 5, 1, PugoIds.ORIGIN_MANUAL])
	assert_eq(director.select(later, 7, false, 0), &"", "a Device comes alive once per run")
	var automatic := PackedInt64Array([30, PugoIds.EVENT_EGGBUCKS_EARNED, 5, 1, 1])
	assert_eq(
		director.select(automatic, 7, false, 0),
		PresentationDirector.FIRST_AUTOMATION,
		"the first automatic outcome gets the double take"
	)
	assert_eq(
		director.select(
			PackedInt64Array([40, PugoIds.EVENT_EGGBUCKS_EARNED, 5, 1, 1]), 7, false, 0
		),
		&"",
		"routine automatic work gets no avatar cue"
	)
	assert_eq(
		director.select(PackedInt64Array([5, PugoIds.EVENT_EGGBUCKS_EARNED, 5, 1, 1]), 8, false, 0),
		PresentationDirector.FIRST_AUTOMATION,
		"a new run is a new first"
	)
	var crack := PackedInt64Array([50, PugoIds.EVENT_FRACTURED, 0, 0, 1])
	assert_eq(
		director.select(crack, 7, false, 1000),
		PresentationDirector.EGG_FRACTURE,
		"an incident reacts"
	)
	assert_eq(
		director.select(PackedInt64Array([60, PugoIds.EVENT_FRACTURED, 0, 0, 1]), 7, false, 2000),
		&"",
		"repeats wait out the cooldown"
	)
	assert_eq(
		director.select(
			PackedInt64Array([70, PugoIds.EVENT_FRACTURED, 0, 0, 1]),
			7,
			false,
			1000 + PresentationDirector.INCIDENT_COOLDOWN_MS
		),
		PresentationDirector.EGG_FRACTURE,
		"then react again"
	)
	assert_eq(
		director.select(PackedInt64Array([80, PugoIds.EVENT_TRAPPED, 1, 2, 1]), 7, true, 0),
		&"",
		"catch-up plays nothing"
	)
	assert_eq(
		director.select(PackedInt64Array([80, PugoIds.EVENT_TRAPPED, 1, 2, 1]), 7, false, 0),
		&"",
		"and those ticks stay played"
	)
	assert_eq(
		director.select(
			PackedInt64Array(
				[90, PugoIds.EVENT_ACCEPTED, 2, 1, 1, 90, PugoIds.EVENT_REPLACED, 1, 0, 1]
			),
			7,
			false,
			0
		),
		PresentationDirector.REPLACEMENT_READY,
		"a fresh egg's lift outranks the catch nod"
	)
	director.request(PresentationDirector.LESSON_COMPLETE, 0)
	director.request(PresentationDirector.GREET, 0, true)
	assert_eq(
		director.select(PackedInt64Array(), 7, false, 0),
		PresentationDirector.GREET,
		"a direct tap is acknowledged first"
	)
	director.request(PresentationDirector.PAUSED, 0)
	assert_eq(
		director.select(PackedInt64Array(), 7, false, PresentationDirector.REQUEST_EXPIRY_MS + 1),
		&"",
		"stale requests expire"
	)
	director.request(&"unknown", 0)
	assert_eq(director.select(PackedInt64Array(), 7, false, 0), &"", "unknown cues are refused")
	director.quiet = true
	director.request(PresentationDirector.LESSON_COMPLETE, 0)
	assert_eq(
		director.select(
			PackedInt64Array([100, PugoIds.EVENT_TRAPPED, 1, 2, 1]), 7, false, 9_000_000
		),
		&"",
		"quiet mode drops unsolicited reactions"
	)
	assert_eq(
		director.select(PackedInt64Array([110, PugoIds.EVENT_RELEASED, 1, 3, 1]), 7, false, 0),
		PresentationDirector.RELEASE_EGG,
		"but keeps release synchronization"
	)
	director.request(PresentationDirector.ACKNOWLEDGE, 0, true)
	assert_eq(
		director.select(PackedInt64Array(), 7, false, 0),
		PresentationDirector.ACKNOWLEDGE,
		"and what the player asked for"
	)
	for _index: int in PresentationDirector.MAX_REQUESTS + 3:
		director.request(PresentationDirector.ACKNOWLEDGE, 0, true)
	assert_eq(
		director.select(PackedInt64Array(), 7, false, 0),
		PresentationDirector.ACKNOWLEDGE,
		"requests stay bounded"
	)
	assert_true(director.history.size() <= 64, "history stays bounded")


func test_achievements_unlock_once_from_canonical_metrics() -> void:
	var path := ROOT + "_achievements.cfg"
	DirAccess.remove_absolute(path)
	var stats := PlayerStatistics.new(path)
	var lessons := {}
	var done := func(code: String) -> bool: return lessons.has(code)
	var achievements := Achievements.new(path)
	assert_eq(achievements.evaluate(stats, done), [], "nothing before any evidence")
	assert_eq(achievements.completion(stats, done), 0, "0% to start")
	lessons["L01"] = true
	assert_eq(
		achievements.evaluate(stats, done),
		["first_steps.youre_hired"],
		"a lesson receipt unlocks You're Hired!"
	)
	assert_eq(achievements.owned_cosmetics(), ["pugo.chest.recruit_ribbon"], "and its cosmetic")
	assert_eq(achievements.earned_titles(), ["new_recruit"], "and its title")
	var events := PackedInt64Array(
		[
			5,
			PugoIds.EVENT_COUNTED,
			4,
			1,
			PugoIds.ORIGIN_MANUAL,
			5,
			PugoIds.EVENT_EGGBUCKS_EARNED,
			9,
			1,
			PugoIds.ORIGIN_MANUAL,
			8,
			PugoIds.EVENT_ACCEPTED,
			2,
			1,
			1,
			8,
			PugoIds.EVENT_EGGBUCKS_EARNED,
			3,
			1,
			1,
		]
	)
	stats.fold(11, events, 8, {9: PugoIds.DEVICE_COUNTER, 3: PugoIds.DEVICE_JOURNEY})
	assert_eq(
		[
			stats.value("counter_manual"),
			stats.value("journey_automatic"),
			stats.value(PlayerStatistics.AUTOMATIC_OUTCOMES)
		],
		[1, 1, 1],
		"per-family and per-cause outcomes"
	)
	var fresh := achievements.evaluate(stats, done, stats.changed)
	assert_eq(
		fresh,
		[
			"first_steps.making_it_count",
			"automation.look_no_hands",
			"little_machines.safe_and_sound"
		],
		"only dependent achievements are evaluated, all crossed thresholds unlock"
	)
	assert_eq(achievements.evaluate(stats, done), [], "receipts never repeat")
	var catalog := achievements.catalog(stats, done)
	assert_eq(
		[catalog[0]["stage"], catalog[1]["stage"], catalog[2]["stage"]],
		[2, 3, 0],
		"Clicker built by hand, Journey automated, Little Bloom not yet discovered; mastery never faked"
	)
	assert_true(
		achievements.completion(stats, done) > 0 and achievements.completion(stats, done) < 100,
		"completion is partial"
	)
	assert_true(achievements.save(), "receipts saved")
	var reopened := Achievements.new(path)
	assert_eq(reopened.unlocked.size(), 4, "receipts survive restarts")
	assert_eq(reopened.evaluate(stats, done), [], "and stay unique")
	assert_false(Achievements.met({}, stats, done), "an empty condition is never met")
	assert_eq(Achievements.lookup("missing"), {}, "unknown definitions are empty")


func test_avatar_profile_is_appearance_only_and_persists() -> void:
	var path := ROOT + "_avatar.cfg"
	DirAccess.remove_absolute(path)
	var profile := AvatarProfile.new(path)
	var owned: Array = ["pugo.head.safety_helmet"]
	assert_false(
		profile.equip("pugo.face.executive_spectacles", owned), "unowned cosmetics cannot be worn"
	)
	assert_false(profile.equip("pugo.hat.unknown", owned), "unknown cosmetics are refused")
	assert_true(profile.equip("pugo.head.safety_helmet", owned), "owned cosmetics can")
	assert_eq(profile.appearance(owned), ["pugo.head.safety_helmet"], "and appear")
	assert_eq(profile.appearance([]), [], "items no longer owned fall back to the original look")
	assert_eq(profile.title_label([]), AvatarProfile.DEFAULT_TITLE_LABEL, "default title")
	assert_false(profile.select_title("automation_assistant", []), "unearned titles are refused")
	assert_true(profile.select_title("new_recruit", ["new_recruit"]), "earned titles can be chosen")
	assert_eq(profile.title_label(["new_recruit"]), "New Recruit", "and shown")
	profile.motion = AvatarProfile.Motion.GENTLE
	profile.quiet = true
	profile.show_avatar = false
	assert_true(profile.save(), "saved")
	var reopened := AvatarProfile.new(path)
	assert_eq(
		[
			reopened.motion,
			reopened.quiet,
			reopened.show_avatar,
			reopened.title,
			reopened.equipped[AvatarProfile.SLOT_HEAD]
		],
		[AvatarProfile.Motion.GENTLE, true, false, "new_recruit", "pugo.head.safety_helmet"],
		"the profile survives restarts"
	)
	reopened.unequip(AvatarProfile.SLOT_HEAD)
	assert_eq(reopened.appearance(owned), [], "removed")
	assert_true(reopened.select_title("", []), "no title is always allowed")


func test_narrative_history_stays_bounded() -> void:
	var path := ROOT + "_narrative_bounded.cfg"
	DirAccess.remove_absolute(path)
	var director := NarrativeDirector.new(path)
	assert_eq(director.history.size(), 0, "a fresh director has shown nothing")
	var shown := NarrativeDirector.MAX_HISTORY + 5
	for index: int in shown:
		director.push(NarrativeDirector.DIAGNOSTIC, "note %d" % index)
		director.next_message()
	assert_eq(
		director.history.size(),
		NarrativeDirector.MAX_HISTORY,
		"a session of recurring beats keeps a bounded history"
	)
	assert_eq(director.history[0].text, "note 5", "the oldest messages leave first")
	assert_eq(director.history.back().text, "note %d" % (shown - 1), "the newest is kept")


func test_completion_punchline_follows_the_achievement() -> void:
	var path := ROOT + "_punchline.cfg"
	DirAccess.remove_absolute(path)
	var director := NarrativeDirector.new(path)
	assert_eq(director.on_event("lesson_complete"), 3, "achievement plus Pugo's reset")
	var order: Array[String] = []
	while director.pending() > 0:
		order.append(director.next_message().category)
	assert_eq(
		order,
		[NarrativeDirector.ACHIEVEMENT, NarrativeDirector.PUGO_LINE, NarrativeDirector.PUGO_LINE],
		"the game credits the player before Pugo downplays it"
	)


func _counter_id() -> int:
	for part: Dictionary in _describe(_template(PugoIds.TEMPLATE_CLICKER, "Clicker")):
		if int(part["kind"]) == PugoIds.KIND_COUNTER:
			return int(part["id"])
	return 0


func _describe(bytes: PackedByteArray) -> Array:
	var project := PugoProject.new()
	project.load_bytes(bytes)
	return project.describe()["parts"]


func _save_with_journal(library: ProjectLibrary, id: String, world: ActiveRun) -> void:
	library.save_world(
		id,
		world.project.to_bytes(),
		world.session.checkpoint(),
		world.ledger.to_bytes(),
		2,
		world.run_id,
		world.watermark()
	)


func test_lesson_runner_words_hints_and_records() -> void:
	var path := ROOT + "_lessons.cfg"
	DirAccess.remove_absolute(path)
	var runner := LessonRunner.new(path)
	assert_false(runner.load(99), "unknown lesson")
	assert_true(runner.load(PugoIds.LESSON_HELLO_PUGO), "L01")
	assert_eq(runner.text["goal"], "Give it a little tap.", "final wording")
	assert_eq(runner.next_hint(), "The counter keeps count of things that happen.", "purpose first")
	runner.next_hint()
	runner.next_hint()
	assert_eq(runner.next_hint(), runner.next_hint(), "the ladder stops at demonstration")
	assert_false(runner.objective_done(0), "nothing yet")
	assert_false(runner.is_completed("L01"), "no record yet")
	runner.mark_complete("L01")
	assert_true(LessonRunner.new(path).is_completed("L01"), "completion persists")
	var empty := LessonRunner.new(path)
	assert_eq(empty.next_hint(), "", "no lesson loaded, no hint")


func test_feedback_cues_are_sparse_and_ordered() -> void:
	var router := FeedbackRouter.new()
	var events := PackedInt64Array(
		[
			0,
			PugoIds.EVENT_COUNTED,
			4,
			1,
			0,
			0,
			PugoIds.EVENT_PRESSED,
			3,
			1,
			0,
			0,
			PugoIds.EVENT_ACCEPTED,
			2,
			1,
			1,
			0,
			PugoIds.EVENT_COUNTED,
			4,
			2,
			1,
			0,
			PugoIds.EVENT_SPILL_EXPIRED,
			0,
			1,
			1,
		]
	)
	var cues := router.cues_for(events, false)
	assert_eq(
		cues,
		[FeedbackRouter.CUE_FIRST_CATCH, FeedbackRouter.CUE_PRESS, FeedbackRouter.CUE_COUNT],
		"deduplicated, prioritized"
	)
	var again := router.cues_for(PackedInt64Array([0, PugoIds.EVENT_ACCEPTED, 2, 2, 1]), false)
	assert_eq(again, [FeedbackRouter.CUE_CATCH], "routine catches are not celebrated")
	assert_true(router.cues_for(events, true).is_empty(), "catch-up plays nothing")
	var all_kinds := PackedInt64Array(
		[
			0,
			PugoIds.EVENT_RELEASED,
			1,
			1,
			0,
			0,
			PugoIds.EVENT_FRACTURED,
			0,
			1,
			1,
			0,
			PugoIds.EVENT_COUNTER_BUSY,
			4,
			32,
			0,
			0,
			PugoIds.EVENT_CHARGED,
			8,
			9,
			1,
		]
	)
	assert_eq(
		router.cues_for(all_kinds, false),
		[FeedbackRouter.CUE_CRACK, FeedbackRouter.CUE_RELEASE, FeedbackRouter.CUE_BUSY],
		"capped at three"
	)


func test_services_are_local_stubs() -> void:
	var services := LocalServices.new()
	assert_eq(services.account_state(), LocalServices.ACCOUNT_GUEST, "guest")
	assert_eq(
		services.save_to_cloud("p1", PackedByteArray()),
		LocalServices.Status.UNAVAILABLE,
		"no cloud yet"
	)
	assert_eq(
		services.track("game_started", {}), LocalServices.Status.UNAVAILABLE, "no telemetry yet"
	)


static func _part_value(world: ActiveRun, part_id: int) -> int:
	var parts := world.session.parts()
	for base: int in range(0, parts.size(), PugoIds.PART_STRIDE):
		if int(parts[base + PugoIds.PART_ID]) == part_id:
			return int(parts[base + PugoIds.PART_VALUE])
	return -1


static func _wipe(path: String) -> void:
	var dir := DirAccess.open(path)
	if dir == null:
		return
	for sub: String in dir.get_directories():
		_wipe(path + "/" + sub)
	for file: String in dir.get_files():
		DirAccess.remove_absolute(path + "/" + file)
	DirAccess.remove_absolute(path)
