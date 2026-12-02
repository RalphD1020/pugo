class_name PugoApp
extends Control

## Application root: composes the screens over one local library and keeps
## the active run safe. Closing Pugo never pauses (RUN-ACTIVE-01): the run is
## saved and keeps accruing eligible time; on return it catches up. Saves are
## periodic and on every lifecycle notification that may precede a close.
##
## See also: /docs/reference/godot.md (App shell)

const LIBRARY_ROOT := "user://library"
const LESSON_RECORDS := "user://lessons.cfg"
const SAVE_SECONDS := 5.0

var library: ProjectLibrary
var home: HomeScreen
var play: PlayScreen
var lessons: LessonsScreen
var _since_save := 0.0


func _init(root: String = LIBRARY_ROOT, records: String = LESSON_RECORDS) -> void:
	library = ProjectLibrary.new(root)
	home = HomeScreen.new(library)
	play = PlayScreen.new(library, records, func() -> int: return now_micros())
	home.player_stats = play.player_stats
	home.achievements = play.achievements
	home.profile = play.profile
	home.lesson_done = play.lesson_completed
	lessons = LessonsScreen.new(LessonRunner.new(records))


func _ready() -> void:
	get_window().size_changed.connect(apply_ui_scale)
	apply_ui_scale()
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	theme = PugoTheme.theme()
	for screen: Control in [home, play, lessons]:
		add_child(screen)
	home.open_requested.connect(open_world)
	home.lessons_requested.connect(func() -> void: show_screen(lessons))
	play.back_requested.connect(_leave_play)
	play.world_changed.connect(home.refresh)
	home.world_created.connect(func() -> void: play.note_milestone("projects_created"))
	home.profile_changed.connect(play.apply_profile)
	home.cosmetic_equipped.connect(
		func(slot: String, cosmetic: String) -> void:
			play.analytics.record(
				"cosmetic_equipped",
				{"slot": slot, "cosmetic_id": cosmetic},
				"personal_project",
				"client_observation"
			)
	)
	lessons.back_requested.connect(func() -> void: show_screen(home))
	lessons.lesson_requested.connect(start_lesson)
	show_screen(home)
	var active := library.active_project()
	if active != "":
		open_world(active)


## One UI unit is at least one screen point (a CSS pixel on the Web): the
## logical size follows the window divided by the display's scale, so a
## 48-unit target is a real 48-point target on a small phone instead of a
## shrunken desktop layout. Containers reflow; the board zooms on its own.
func apply_ui_scale() -> void:
	var window := get_window()
	var points := maxf(1.0, DisplayServer.screen_get_scale())
	window.content_scale_size = Vector2i((Vector2(window.size) / points).round())


## Wall-clock microseconds: the persisted ledger spans app closures; the core
## ledger ignores time that moves backward.
static func now_micros() -> int:
	return int(Time.get_unix_time_from_system() * 1_000_000.0)


func show_screen(screen: Control) -> void:
	for child: Control in [home, play, lessons]:
		child.visible = child == screen
		child.process_mode = (
			Node.PROCESS_MODE_INHERIT
			if child == screen or child == play
			else Node.PROCESS_MODE_DISABLED
		)


func open_world(id: String) -> void:
	play.save_now()
	if play.open_project(id):
		show_screen(play)


func start_lesson(lesson_id: int) -> void:
	play.save_now()
	if play.open_lesson(lesson_id):
		show_screen(play)


func _leave_play() -> void:
	play.save_now()
	home.refresh()
	if play.is_lesson():
		show_screen(lessons)
	else:
		show_screen(home)


func _process(delta: float) -> void:
	_since_save += delta
	if _since_save >= SAVE_SECONDS:
		_since_save = 0.0
		play.save_now()


func _notification(what: int) -> void:
	if (
		what
		in [
			NOTIFICATION_WM_CLOSE_REQUEST,
			NOTIFICATION_APPLICATION_PAUSED,
			NOTIFICATION_APPLICATION_FOCUS_OUT,
			NOTIFICATION_WM_GO_BACK_REQUEST
		]
	):
		play.save_now()
