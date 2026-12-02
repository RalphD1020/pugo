class_name LessonsScreen
extends Control

## The Discovery Book (LESSON-01): a separate mode, never the Project wizard.
## Only qualified lessons open; the rest show their place in the book.
##
## See also: /game/src/domain/lesson_runner.gd

signal lesson_requested(lesson_id: int)
signal back_requested

## LESSON §3.1 titles; L01 is the qualified lesson in this build.
const BOOK := [
	["L01", "Hello, Pugo!", "Meet your little machine and see what it can do."],
	["L02", "Little Clicker", "Make something that counts every time you press it."],
	["L03", "Make It Your Own", "Give your creation a little personality."],
	["L04", "Little Journey", "Make a path for your Egg."],
	["L05", "A Safe Landing", "Give your Egg a softer place to land."],
	["L06", "Round and Round", "Make your journey happen again and again."],
	["L07", "Count for Me", "Let your machine count for you, and join in whenever you like."],
	["L08", "Little Bloom", "Bring a little mechanical flower to life."],
	["L09", "Every Third Journey", "Make something special happen every third trip."],
	["L10", "Morning Clock", "Give your little world its own rhythm."],
	["L11", "A Helping Ball", "Make a smaller machine help your bigger one."],
	["L12", "Little Counterweight", "Save a little energy for later."],
	["L13", "A World That Runs Itself", "Bring your little machines together."],
]
const AVAILABLE := {"L01": PugoIds.LESSON_HELLO_PUGO}

var runner: LessonRunner


func _init(records: LessonRunner) -> void:
	runner = records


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
	var back := PugoTheme.button("Back")
	back.pressed.connect(func() -> void: back_requested.emit())
	stack.add_child(back)
	stack.add_child(PugoTheme.label("Lessons & Challenges", PugoTheme.TITLE_SIZE))
	for entry: Array in BOOK:
		var code := str(entry[0])
		var line := PugoTheme.row()
		var done := runner.is_completed(code)
		var open := PugoTheme.button(
			("✓ " if done else "") + "%s  %s" % [code, entry[1]], AVAILABLE.has(code)
		)
		open.disabled = not AVAILABLE.has(code)
		open.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		if AVAILABLE.has(code):
			var lesson_id := int(AVAILABLE[code])
			open.pressed.connect(func() -> void: lesson_requested.emit(lesson_id))
		line.add_child(open)
		line.add_child(
			PugoTheme.label(
				str(entry[2]) if AVAILABLE.has(code) else "Coming soon", PugoTheme.FONT_SIZE, true
			)
		)
		stack.add_child(line)
