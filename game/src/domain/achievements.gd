class_name Achievements
extends RefCounted

## Permanent account progression (ACH, COLL, MASTERY, REWARD): achievements,
## the Inventor's Catalog and the Founding Workshop completion tracker, all
## evaluated by one condition evaluator over committed evidence — Player
## statistics and lesson completion receipts. No second counter exists: every
## condition reads a canonical metric. Receipts are permanent and idempotent;
## nothing here grants Eggbucks, energy or production.
##
## See also: /game/src/domain/player_statistics.gd, /game/src/domain/avatar_profile.gd

const SECTION := "achievements"
const COLLECTION := "core.founding_workshop"
const COLLECTION_REVISION := 1

## Declarative definitions. condition: {metric, at_least} or {lesson}.
const DEFINITIONS: Array[Dictionary] = [
	{
		"id": "first_steps.youre_hired",
		"title": "You're Hired!",
		"description": "Complete your first lesson.",
		"category": "first_steps",
		"condition": {"lesson": "L01"},
		"cosmetic": "pugo.chest.recruit_ribbon",
		"player_title": "new_recruit"
	},
	{
		"id": "first_steps.making_it_count",
		"title": "Making It Count",
		"description": "Count by hand in one of your own workshops.",
		"category": "first_steps",
		"condition": {"metric": "counter_manual", "at_least": 1},
		"cosmetic": "pugo.neck.tiny_bow_tie",
		"player_title": "junior_eggineer"
	},
	{
		"id": "first_steps.my_first_workshop",
		"title": "My First Workshop",
		"description": "Start a world of your own.",
		"category": "first_steps",
		"condition": {"metric": "projects_created", "at_least": 1}
	},
	{
		"id": "automation.look_no_hands",
		"title": "Look, No Hands!",
		"description": "A Device completes its work on its own.",
		"category": "automation",
		"condition": {"metric": PlayerStatistics.AUTOMATIC_OUTCOMES, "at_least": 1},
		"cosmetic": "pugo.face.executive_spectacles",
		"player_title": "automation_assistant"
	},
	{
		"id": "little_machines.safe_and_sound",
		"title": "Safe and Sound",
		"description": "Catch an egg safely.",
		"category": "little_machines",
		"condition": {"metric": "eggs_caught", "at_least": 1},
		"cosmetic": "pugo.head.safety_helmet"
	},
	{
		"id": "little_machines.every_little_thing_counts",
		"title": "Every Little Thing Counts",
		"description": "Count 100 times.",
		"category": "little_machines",
		"condition": {"metric": "counts", "at_least": 100}
	},
	{
		"id": "little_machines.going_somewhere",
		"title": "Going Somewhere",
		"description": "Complete 100 egg journeys.",
		"category": "little_machines",
		"condition": {"metric": "eggs_caught", "at_least": 100}
	},
	{
		"id": "eggonomics.pocket_change",
		"title": "Pocket Change",
		"description": "Earn 100 Eggbucks across your workshops.",
		"category": "eggonomics",
		"condition": {"metric": PlayerStatistics.EGGBUCKS, "at_least": 100}
	},
	{
		"id": "eggonomics.seed_capital",
		"title": "Seed Capital",
		"description": "Earn 1,000 Eggbucks across your workshops.",
		"category": "eggonomics",
		"condition": {"metric": PlayerStatistics.EGGBUCKS, "at_least": 1000},
		"cosmetic": "pugo.chest.golden_lapel_pin"
	},
	{
		"id": "eggonomics.eggcellent_returns",
		"title": "Eggcellent Returns",
		"description": "Earn 10,000 Eggbucks across your workshops.",
		"category": "eggonomics",
		"condition": {"metric": PlayerStatistics.EGGBUCKS, "at_least": 10000}
	},
	{
		"id": "peculiarities.unscheduled_omelette",
		"title": "Unscheduled Omelette",
		"description": "Your first egg didn't quite make it.",
		"category": "peculiarities",
		"condition": {"metric": "eggs_broken", "at_least": 1},
		"cosmetic": "pugo.chest.omelette_badge"
	},
	{
		"id": "peculiarities.professional_reset",
		"title": "A Professional Reset",
		"description": "Turn a counter's reset knob.",
		"category": "peculiarities",
		"condition": {"metric": "resets", "at_least": 1}
	},
]

## Inventor's Catalog: the four MVP-0 Device families and their stages.
## A stage is reached from a lesson receipt or a canonical metric; mastery
## challenges do not exist yet, so mastery stays open (never faked).
const DEVICES: Array[Dictionary] = [
	{
		"id": "little_clicker",
		"label": "Little Clicker",
		"stages":
		[
			{"lesson": "L01"},
			{"metric": "counter_outcomes", "at_least": 1},
			{"metric": "counter_automatic", "at_least": 1},
			{}
		]
	},
	{
		"id": "little_journey",
		"label": "Little Journey",
		"stages":
		[
			{"lesson": "L01"},
			{"metric": "journey_outcomes", "at_least": 1},
			{"metric": "journey_automatic", "at_least": 1},
			{}
		]
	},
	{"id": "little_bloom", "label": "Little Bloom", "stages": [{}, {}, {}, {}]},
	{"id": "morning_clock", "label": "Morning Clock", "stages": [{}, {}, {}, {}]},
]
const STAGE_NAMES: Array[String] = ["Discovered", "Built", "Automated", "Mastered"]

## achievement id -> unlock order (1-based), permanent.
var unlocked: Dictionary = {}
var _path := ""
## metric -> achievement ids depending on it (reverse dependency index).
var _by_metric: Dictionary = {}


func _init(records_path: String) -> void:
	_path = records_path
	for definition: Dictionary in DEFINITIONS:
		var metric := str((definition["condition"] as Dictionary).get("metric", ""))
		if metric != "":
			if not _by_metric.has(metric):
				_by_metric[metric] = []
			(_by_metric[metric] as Array).append(definition["id"])
	var record := ConfigFile.new()
	if record.load(_path) == OK and record.has_section(SECTION):
		for key: String in record.get_section_keys(SECTION):
			unlocked[key] = int(record.get_value(SECTION, key, 0))


## Evaluates unfinished achievements (only those depending on `changed`
## metrics when given) and records new receipts exactly once. Returns the
## newly unlocked ids in definition order. Several thresholds crossed by one
## large advance all unlock together.
func evaluate(stats: PlayerStatistics, lesson_done: Callable, changed: Array = []) -> Array[String]:
	var candidates: Array = []
	if changed.is_empty():
		candidates = DEFINITIONS.map(
			func(definition: Dictionary) -> String: return definition["id"]
		)
	else:
		for metric: String in changed:
			candidates.append_array(_by_metric.get(metric, []))
	var fresh: Array[String] = []
	for definition: Dictionary in DEFINITIONS:
		var id := str(definition["id"])
		if unlocked.has(id) or not candidates.has(id):
			continue
		if met(definition["condition"], stats, lesson_done):
			unlocked[id] = unlocked.size() + 1
			fresh.append(id)
	return fresh


static func met(condition: Dictionary, stats: PlayerStatistics, lesson_done: Callable) -> bool:
	if condition.has("lesson"):
		return bool(lesson_done.call(str(condition["lesson"])))
	if condition.has("metric"):
		return stats.value(str(condition["metric"])) >= int(condition["at_least"])
	return false


static func lookup(id: String) -> Dictionary:
	for entry: Dictionary in DEFINITIONS:
		if entry["id"] == id:
			return entry
	return {}


## Cosmetics owned through receipts (the default look needs none).
func owned_cosmetics() -> Array[String]:
	var owned: Array[String] = []
	for entry: Dictionary in DEFINITIONS:
		if unlocked.has(entry["id"]) and entry.has("cosmetic"):
			owned.append(str(entry["cosmetic"]))
	return owned


func earned_titles() -> Array[String]:
	var titles: Array[String] = []
	for entry: Dictionary in DEFINITIONS:
		if unlocked.has(entry["id"]) and entry.has("player_title"):
			titles.append(str(entry["player_title"]))
	return titles


## Highest catalog stage reached per Device (0 = not yet discovered).
func catalog(stats: PlayerStatistics, lesson_done: Callable) -> Array[Dictionary]:
	var rows: Array[Dictionary] = []
	for device: Dictionary in DEVICES:
		var reached := 0
		for stage: Dictionary in device["stages"]:
			if not met(stage, stats, lesson_done):
				break
			reached += 1
		rows.append(
			{
				"id": device["id"],
				"label": device["label"],
				"stage": reached,
				"stages": (device["stages"] as Array).size()
			}
		)
	return rows


## Founding Workshop completion: the equal-weight average of its groups
## (achievements; Device discoveries; Device catalog stages). Percent 0–100.
func completion(stats: PlayerStatistics, lesson_done: Callable) -> int:
	var devices := catalog(stats, lesson_done)
	var discovered := (
		devices.filter(func(row: Dictionary) -> bool: return int(row["stage"]) >= 1).size()
	)
	var stages := 0
	var stage_total := 0
	for row: Dictionary in devices:
		stages += int(row["stage"])
		stage_total += int(row["stages"])
	var groups := [
		float(unlocked.size()) / DEFINITIONS.size(),
		float(discovered) / DEVICES.size(),
		float(stages) / stage_total,
	]
	var total := 0.0
	for share: float in groups:
		total += share
	return roundi(100.0 * total / groups.size())


func save() -> bool:
	var record := ConfigFile.new()
	record.load(_path)
	for id: String in unlocked:
		record.set_value(SECTION, id, unlocked[id])
	return record.save(_path) == OK
