class_name LessonRunner
extends RefCounted

## Lessons & Challenges for one lesson (LESSON-01): the core definition and
## progress, player-facing words, the four-level hint ladder and local
## completion records. Objectives complete only from committed session events
## (PugoLesson.observe); this class adds wording and persistence, no rules.
##
## See also: /core/include/pugo/core/lesson.hpp

## L01 — Hello, Pugo! (LESSON §3.1 final wording).
const HELLO_PUGO := {
	"code": "L01",
	"title": "Hello, Pugo!",
	"summary": "Meet your little machine and see what it can do.",
	"goal": "Give it a little tap.",
	"objectives":
	["Tap the button so the counter goes up.", "Watch an egg land safely in the catcher."],
	"hints":
	[
		"The counter keeps count of things that happen.",
		"The button is connected to the counter: each tap adds one.",
		"The round button sits beside the counter. Tap it.",
		"Watch: tap the button once, then watch the counter turn.",
	],
}
const RECORD_SECTION := "lessons"

var lesson := PugoLesson.new()
var text: Dictionary = {}
var hint_level := 0
var _record_path := ""


func _init(record_path: String) -> void:
	_record_path = record_path


func load(lesson_id: int) -> bool:
	if not lesson.load(lesson_id):
		return false
	text = HELLO_PUGO
	hint_level = 0
	return true


## The next hint (Purpose → Relationship → Arrangement → Demonstration).
func next_hint() -> String:
	var hints: Array = text.get("hints", [])
	if hints.is_empty():
		return ""
	var hint := str(hints[mini(hint_level, hints.size() - 1)])
	hint_level = mini(hint_level + 1, hints.size() - 1)
	return hint


## Folds committed events; true the moment the lesson completes (once).
func observe(events: PackedInt64Array) -> bool:
	var completed := lesson.observe(events)
	if completed:
		mark_complete(lesson.code())
	return completed


func objective_done(index: int) -> bool:
	var objective := lesson.objective(index)
	return not objective.is_empty() and int(objective["progress"]) >= int(objective["required"])


func is_completed(code: String) -> bool:
	var record := ConfigFile.new()
	record.load(_record_path)
	return bool(record.get_value(RECORD_SECTION, code, false))


func mark_complete(code: String) -> void:
	var record := ConfigFile.new()
	record.load(_record_path)
	record.set_value(RECORD_SECTION, code, true)
	record.save(_record_path)
