class_name HomeScreen
extends Control

## The welcome: Pugo, the active world first, then the Project library, a new
## Project from a released template, and Lessons & Challenges. Guests play
## immediately; accounts arrive later behind LocalServices.
##
## See also: /docs/concepts/ux.md

signal open_requested(project_id: String)
signal lessons_requested
## A world was created (a Player milestone).
signal world_created
## Pugo's wardrobe or presentation preferences changed.
signal profile_changed
signal cosmetic_equipped(slot: String, cosmetic_id: String)

## Presentation-only greeting when the mascot is tapped (never a reward).
const GREETING := "Yes, yes. Very good supervision."

const TEMPLATES := [
	[PugoIds.TEMPLATE_STARTER, "A working little world"],
	[PugoIds.TEMPLATE_CLICKER, "Little Clicker"],
	[PugoIds.TEMPLATE_JOURNEY, "Little Journey"],
	[PugoIds.TEMPLATE_BLANK, "Blank"],
]

static var _base64 := RegEx.create_from_string("^[A-Za-z0-9+/]+={0,2}$")

var library: ProjectLibrary
## Lifetime Player records for the Workshop Journal (shared with PlayScreen).
var player_stats: PlayerStatistics
## Permanent achievements and Pugo's wardrobe (shared with PlayScreen).
var achievements: Achievements
var profile: AvatarProfile
## code -> bool: lesson completion receipts.
var lesson_done := func(_code: String) -> bool: return false
var _list := PugoTheme.column()
var _journal := PugoTheme.column()
var _wardrobe := PugoTheme.column()
var _settings := PugoTheme.column()
var _greeting := PugoTheme.label("", PugoTheme.FONT_SIZE, true)
var _name := LineEdit.new()
var _transfer := LineEdit.new()
var _message := PugoTheme.label("", PugoTheme.FONT_SIZE, true)


func _init(owner_library: ProjectLibrary) -> void:
	library = owner_library


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var scroll := ScrollContainer.new()
	scroll.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	add_child(scroll)
	var stack := PugoTheme.column()
	stack.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var page := PugoTheme.page()
	page.add_child(stack)
	scroll.add_child(page)
	var mascot := TextureRect.new()
	mascot.name = "Mascot"
	mascot.texture = PugoSprites.texture(PugoSprites.PUGO)
	mascot.custom_minimum_size = Vector2(192, 192)
	mascot.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	mascot.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	mascot.mouse_filter = Control.MOUSE_FILTER_STOP
	mascot.gui_input.connect(
		func(event: InputEvent) -> void:
			if (
				event is InputEventMouseButton and (event as InputEventMouseButton).pressed
				or event is InputEventScreenTouch and (event as InputEventScreenTouch).pressed
			):
				greet()
	)
	stack.add_child(mascot)
	_greeting.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	stack.add_child(_greeting)
	var wordmark := PugoTheme.label("Pugo", PugoTheme.TITLE_SIZE)
	wordmark.name = "Wordmark"
	wordmark.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	stack.add_child(wordmark)
	var tagline := PugoTheme.label(
		"Make little machines that make your day · Open beta", PugoTheme.FONT_SIZE, true
	)
	tagline.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	stack.add_child(tagline)
	var lessons := PugoTheme.button("Lessons & Challenges")
	lessons.pressed.connect(func() -> void: lessons_requested.emit())
	stack.add_child(lessons)
	stack.add_child(PugoTheme.label("Your worlds", PugoTheme.HEADING_SIZE))
	stack.add_child(_list)
	stack.add_child(PugoTheme.label("Workshop Journal", PugoTheme.HEADING_SIZE))
	_journal.name = "Journal"
	stack.add_child(_journal)
	stack.add_child(PugoTheme.label("Pugo's wardrobe", PugoTheme.HEADING_SIZE))
	_wardrobe.name = "Wardrobe"
	stack.add_child(_wardrobe)
	stack.add_child(PugoTheme.label("Presentation", PugoTheme.HEADING_SIZE))
	_settings.name = "Presentation"
	stack.add_child(_settings)
	stack.add_child(PugoTheme.label("Start a new world", PugoTheme.HEADING_SIZE))
	_name.placeholder_text = "Name your world"
	_name.custom_minimum_size = Vector2(0, PugoTheme.TARGET)
	stack.add_child(_name)
	var choices := PugoTheme.row()
	for entry: Array in TEMPLATES:
		var template_id := int(entry[0])
		var choice := PugoTheme.button(str(entry[1]))
		choice.pressed.connect(func() -> void: create_world(template_id, _name.text))
		choices.add_child(choice)
	stack.add_child(choices)
	stack.add_child(PugoTheme.label("Share a world", PugoTheme.HEADING_SIZE))
	_transfer.placeholder_text = "Paste a world code to import it"
	_transfer.custom_minimum_size = Vector2(0, PugoTheme.TARGET)
	stack.add_child(_transfer)
	var import_button := PugoTheme.button("Import")
	import_button.pressed.connect(func() -> void: import_code(_transfer.text))
	stack.add_child(import_button)
	stack.add_child(_message)
	refresh()


func refresh() -> void:
	for child: Node in _list.get_children():
		child.queue_free()
	var active := library.active_project()
	var worlds := library.list()
	if worlds.is_empty():
		_list.add_child(
			PugoTheme.label("No worlds yet. Start one below.", PugoTheme.FONT_SIZE, true)
		)
	for world: Dictionary in worlds:
		var id := str(world["id"])
		var line := PugoTheme.row()
		var open := PugoTheme.button(
			("● " if id == active else "") + str(world["name"]), id == active
		)
		open.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		open.pressed.connect(func() -> void: open_requested.emit(id))
		var share := PugoTheme.button("Copy code")
		share.pressed.connect(func() -> void: export_code(id))
		line.add_child(open)
		line.add_child(share)
		_list.add_child(line)
	_refresh_journal()


## The Workshop Journal: title, completion, lifetime records that have
## happened (no wall of zeros, Pugo's labels), the Inventor's Catalog and
## achievements. Never a checklist of chores.
func _refresh_journal() -> void:
	for box: Control in [_journal, _wardrobe, _settings]:
		for child: Node in box.get_children():
			child.queue_free()
	if achievements != null and profile != null:
		_journal.add_child(
			PugoTheme.label(
				(
					"%s · Founding Workshop %d%%"
					% [
						profile.title_label(achievements.earned_titles()),
						achievements.completion(player_stats, lesson_done)
					]
				)
			)
		)
	var rows: Array[Dictionary] = []
	if player_stats != null:
		rows = player_stats.journal()
	var shown := 0
	for row: Dictionary in rows:
		if int(row["value"]) > 0:
			_journal.add_child(PugoTheme.label("%s: %d" % [row["label"], row["value"]]))
			shown += 1
	if shown == 0:
		_journal.add_child(
			PugoTheme.label(
				"Your journal fills in as your machines run.", PugoTheme.FONT_SIZE, true
			)
		)
	if achievements == null or profile == null:
		return
	for entry: Dictionary in achievements.catalog(player_stats, lesson_done):
		var stage := int(entry["stage"])
		var state := "Not yet discovered" if stage == 0 else Achievements.STAGE_NAMES[stage - 1]
		_journal.add_child(
			PugoTheme.label(
				"%s: %s (%d/%d)" % [entry["label"], state, stage, entry["stages"]],
				PugoTheme.FONT_SIZE,
				true
			)
		)
	_journal.add_child(
		PugoTheme.label(
			"Achievements: %d/%d" % [achievements.unlocked.size(), Achievements.DEFINITIONS.size()]
		)
	)
	for definition: Dictionary in Achievements.DEFINITIONS:
		if achievements.unlocked.has(definition["id"]):
			_journal.add_child(
				PugoTheme.label(
					"✓ %s — %s" % [definition["title"], definition["description"]],
					PugoTheme.FONT_SIZE,
					true
				)
			)
	_refresh_wardrobe()
	_refresh_settings()


## Owned cosmetics first, each with Equip or Remove; locked items show their
## requirement. Appearance only.
func _refresh_wardrobe() -> void:
	var owned := achievements.owned_cosmetics()
	for definition: Dictionary in Achievements.DEFINITIONS:
		if not definition.has("cosmetic"):
			continue
		var cosmetic := str(definition["cosmetic"])
		var spec: Dictionary = AvatarProfile.COSMETICS[cosmetic]
		if not owned.has(cosmetic):
			_wardrobe.add_child(
				PugoTheme.label(
					"Locked: %s — %s" % [spec["label"], definition["title"]],
					PugoTheme.FONT_SIZE,
					true
				)
			)
			continue
		var worn := str(profile.equipped.get(spec["slot"], "")) == cosmetic
		var toggle := PugoTheme.button(("Remove " if worn else "Wear ") + str(spec["label"]))
		toggle.name = "Wear_" + cosmetic.replace(".", "_")
		toggle.pressed.connect(func() -> void: wear(cosmetic, not worn))
		_wardrobe.add_child(toggle)


func _refresh_settings() -> void:
	var motion := OptionButton.new()
	motion.name = "Motion"
	for label: String in ["Standard motion", "Gentle motion", "Minimal motion"]:
		motion.add_item(label)
	motion.select(profile.motion)
	motion.custom_minimum_size = Vector2(0, PugoTheme.TARGET)
	motion.item_selected.connect(func(index: int) -> void: set_preference("motion", index))
	_settings.add_child(motion)
	for entry: Array in [
		["quiet", "Quiet mode (fewer reactions)", profile.quiet],
		["show_avatar", "Show Pugo while machines run", profile.show_avatar]
	]:
		var box := CheckBox.new()
		box.name = str(entry[0])
		box.text = str(entry[1])
		box.button_pressed = bool(entry[2])
		box.custom_minimum_size = Vector2(0, PugoTheme.TARGET)
		var key := str(entry[0])
		box.toggled.connect(func(pressed: bool) -> void: set_preference(key, pressed))
		_settings.add_child(box)


## Wears or removes an owned cosmetic (appearance only).
func wear(cosmetic: String, on: bool) -> bool:
	var slot := str(AvatarProfile.COSMETICS.get(cosmetic, {}).get("slot", ""))
	if on and not profile.equip(cosmetic, achievements.owned_cosmetics()):
		return false
	if not on:
		profile.unequip(slot)
	profile.save()
	if on:
		cosmetic_equipped.emit(slot, cosmetic)
	profile_changed.emit()
	refresh()
	return true


## Presentation preferences: never change mechanics, Eggbucks or rewards.
func set_preference(key: String, value: Variant) -> void:
	match key:
		"motion":
			profile.motion = (
				clampi(int(value), AvatarProfile.Motion.STANDARD, AvatarProfile.Motion.MINIMAL)
				as AvatarProfile.Motion
			)
		"quiet":
			profile.quiet = bool(value)
		"show_avatar":
			profile.show_avatar = bool(value)
	profile.save()
	profile_changed.emit()


func greet() -> void:
	_greeting.text = GREETING


func create_world(template_id: int, title: String) -> String:
	var project := PugoProject.new()
	project.create_from_template(
		template_id, title.strip_edges() if title.strip_edges() != "" else "My little world"
	)
	var id := library.create(project.to_bytes(), int(Time.get_unix_time_from_system()))
	refresh()
	if id != "":
		world_created.emit()
		open_requested.emit(id)
	return id


## A portable text code for a world (canonical bytes, base64).
func export_code(id: String) -> String:
	var code := Marshalls.raw_to_base64(library.load_project(id))
	DisplayServer.clipboard_set(code)
	_message.text = "World code copied."
	return code


func import_code(code: String) -> String:
	var trimmed := code.strip_edges()
	var id := ""
	# Untrusted text: only well-formed base64 reaches the decoder, then the core validates.
	if trimmed.length() % 4 == 0 and _base64.search(trimmed) != null:
		id = library.import_bytes(
			Marshalls.base64_to_raw(trimmed), int(Time.get_unix_time_from_system())
		)
	_message.text = "Imported." if id != "" else "That code isn't a Pugo world."
	refresh()
	return id
