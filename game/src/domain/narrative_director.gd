class_name NarrativeDirector
extends RefCounted

## Event-driven messages for the shared editor banner, routed from committed
## gameplay facts only. Pugo is the only character: his lines carry his name.
## Everything else is the game's own unattributed text (diagnostics,
## instructions, achievements, mechanical discovery, hints and rare narrative
## framing). Messages never complete an objective, never pause or change the
## simulation, and never replay history after catch-up. With narrative off,
## Pugo and narration are dropped and the game's text remains. Seen
## once-per-profile beats persist beside lesson records, separate from
## simulation saves.
##
## See also: /game/src/app/play_screen.gd, /game/src/domain/lesson_runner.gd

## The only speaker label. Game text has no speaker.
const PUGO := &"Pugo"
const GAME := &""

const DIAGNOSTIC := "diagnostic"
const INSTRUCTION := "instruction"
const ACHIEVEMENT := "achievement"
const DISCOVERY := "discovery"
const HINT := "hint"
const PUGO_LINE := "pugo"
const NARRATION := "narration"

## Priority (higher first). Urgent diagnostics and essential instructions
## lead; the achievement always plays before Pugo's punchline. Ordinary
## objectives live in the quest log, never in this queue, so they cannot
## starve Pugo.
const PRIORITY := {
	DIAGNOSTIC: 6, INSTRUCTION: 5, ACHIEVEMENT: 4, DISCOVERY: 3, HINT: 2, PUGO_LINE: 1, NARRATION: 0
}
## Optional flavor, removed with narrative off and dropped first when full.
const FLAVOR := [PUGO_LINE, NARRATION]
const MAX_QUEUE := 3
## Shown messages kept for replay; the oldest leave first, so a long session
## of recurring beats never grows without bound.
const MAX_HISTORY := 64
const SEEN_SECTION := "narrative_seen"

## L01 as a Device introduction: Pugo treats pressing a counter and dropping
## an egg as professional disciplines he is generously delegating. The game
## states what happened and credits the player; no narration.
const BEATS := {
	"lesson_entered":
	[
		[
			PUGO_LINE,
			(
				"I'd normally demonstrate this myself, but I think you'll benefit "
				+ "more from the experience. There is a technique to it."
			)
		],
	],
	"first_count":
	[
		[DISCOVERY, "Each press advances the counter by one."],
		[PUGO_LINE, "Oh! Yes. That's broadly the approach I take."],
	],
	"first_catch":
	[
		[DISCOVERY, "The catcher caught the egg safely. Pugo brings it back for the next drop."],
		[PUGO_LINE, "I've been perfecting that drop for some time."],
	],
	"egg_broke":
	[
		[DIAGNOSTIC, "The egg cracked on a hard surface. Padding where it lands keeps it whole."],
		[PUGO_LINE, "A planned stress test."],
	],
	"egg_trapped":
	[
		[DIAGNOSTIC, "The egg stopped outside the catcher. Pugo will bring a fresh one."],
		[PUGO_LINE, "We're between milestones."],
	],
	"lesson_complete":
	[
		[
			ACHIEVEMENT,
			(
				"Lesson complete! You've learned to operate a counter and send an egg "
				+ "safely into the catcher. You can keep this world."
			)
		],
		[PUGO_LINE, "Yes. Well. I should hope you've managed to understand that."],
		[PUGO_LINE, "Of course, imagine having to press it every single time."],
	],
}
## Triggers that play once per profile; the rest may recur (with a cooldown
## left to the caller's event coalescing).
const ONCE := ["lesson_entered", "first_count", "first_catch", "lesson_complete"]

var narrative_enabled := true
## The latest messages shown (at most MAX_HISTORY), oldest first, for replay.
var history: Array[NarrativeMessage] = []
var _queue: Array[NarrativeMessage] = []
var _records := ""


func _init(records_path: String) -> void:
	_records = records_path


## Queues the beats for `trigger` unless already seen (once-per-profile) or
## the simulation is catching up. `flavor` is false where Pugo is not offered
## (sandbox play), leaving only the game's text. Returns how many messages
## were queued.
func on_event(trigger: String, catching_up: bool = false, flavor: bool = true) -> int:
	if catching_up or not BEATS.has(trigger):
		return 0
	var once := ONCE.has(trigger)
	if once and has_seen(trigger):
		return 0
	var queued := 0
	for beat: Array in BEATS[trigger]:
		var category: String = beat[0]
		if FLAVOR.has(category) and not (narrative_enabled and flavor):
			continue
		_queue.append(message(category, beat[1]))
		queued += 1
	if once:
		_mark_seen(trigger)
	_sort_queue()
	# Flavor is the first thing dropped when the banner falls behind.
	while _queue.size() > MAX_QUEUE and FLAVOR.has(_queue.back().category):
		_queue.pop_back()
	return queued


## Queues one game message outside the authored beats (an achievement
## announcement): unattributed, prioritized like any other.
func push(category: String, text: String) -> void:
	_queue.append(message(category, text))
	_sort_queue()


## A banner message: only Pugo's lines carry a speaker.
static func message(category: String, text: String) -> NarrativeMessage:
	return NarrativeMessage.new(PUGO if category == PUGO_LINE else GAME, category, text)


## The message to show now (null when idle), and moves it to history.
func next_message() -> NarrativeMessage:
	if _queue.is_empty():
		return null
	var shown: NarrativeMessage = _queue.pop_front()
	history.append(shown)
	while history.size() > MAX_HISTORY:
		history.pop_front()
	return shown


func pending() -> int:
	return _queue.size()


func has_seen(trigger: String) -> bool:
	var record := ConfigFile.new()
	record.load(_records)
	return bool(record.get_value(SEEN_SECTION, trigger, false))


func _sort_queue() -> void:
	_queue.sort_custom(
		func(a: NarrativeMessage, b: NarrativeMessage) -> bool:
			return PRIORITY[a.category] > PRIORITY[b.category]
	)


func _mark_seen(trigger: String) -> void:
	var record := ConfigFile.new()
	record.load(_records)
	record.set_value(SEEN_SECTION, trigger, true)
	record.save(_records)
