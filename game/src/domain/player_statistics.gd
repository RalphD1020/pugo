class_name PlayerStatistics
extends RefCounted

## Player-level lifetime statistics (PLAYER-STAT): historical records across
## every personal Project, folded from committed simulation events. A Player is
## a lifetime scope, never a runtime owner, and holds no spendable Eggbucks;
## lifetime Eggbucks here is a history of what Projects earned.
##
## Contributions are idempotent: each run keeps a cursor (the last tick
## folded), so replaying a run after recovery or catch-up never counts an event
## twice. Only personal runs contribute; lessons, ghosts and previews never do.
## Statistics are local player data, independent of analytics consent.
##
## See also: /game/src/app/play_screen.gd, /game/src/domain/product_analytics.gd

const SECTION := "player_stats"
const CURSORS := "player_stat_cursors"
## Bounded cursor history: the oldest runs are forgotten first (their events
## can no longer be replayed once their Projects have moved on).
const MAX_CURSORS := 64

## Metric id -> [event kind, standard label, playful label]. Labels are
## presentation; ids are the stable record.
const METRICS := {
	"eggs_released":
	[PugoIds.EVENT_RELEASED, "Eggs released", "Eggs entrusted to your supervision"],
	"eggs_caught": [PugoIds.EVENT_ACCEPTED, "Eggs caught", "Eggs safely delivered"],
	"eggs_broken": [PugoIds.EVENT_FRACTURED, "Eggs broken", "Unscheduled omelettes"],
	"eggs_trapped": [PugoIds.EVENT_TRAPPED, "Eggs stuck", "Eggs taking the scenic route"],
	"counts": [PugoIds.EVENT_COUNTED, "Counts", "Things you've clicked"],
	"resets": [PugoIds.EVENT_COUNTER_RESET, "Counter resets", "Fresh starts"],
}
const EGGBUCKS := "eggbucks_earned"
const MANUAL_EGGBUCKS := "eggbucks_manual"
const AUTOMATIC_EGGBUCKS := "eggbucks_automatic"
## Qualified Device outcomes by cause (one per EggbucksEarned commit).
const MANUAL_OUTCOMES := "outcomes_manual"
const AUTOMATIC_OUTCOMES := "outcomes_automatic"
## Device function code -> metric prefix ("counter_outcomes", "counter_manual",
## "counter_automatic"; likewise "journey_").
const FUNCTION_PREFIX := {PugoIds.DEVICE_COUNTER: "counter", PugoIds.DEVICE_JOURNEY: "journey"}

## Metrics changed by the latest fold or count (for dependent evaluators).
var changed: Array[String] = []
var _path := ""
var _values: Dictionary = {}
## run id (as String) -> last folded tick.
var _cursors: Dictionary = {}
var _dirty := false


func _init(records_path: String) -> void:
	_path = records_path
	var record := ConfigFile.new()
	if record.load(_path) != OK:
		return
	for key: String in _keys(record, SECTION):
		_values[key] = int(record.get_value(SECTION, key, 0))
	for key: String in _keys(record, CURSORS):
		_cursors[key] = int(record.get_value(CURSORS, key, -1))


## Folds a personal run's committed events up to `through_tick` (inclusive).
## Events at or before the run's cursor were already counted. `functions`
## maps Device id -> DeviceFunction code for per-family metrics. Returns how
## many events contributed.
func fold(
	run_id: int, events: PackedInt64Array, through_tick: int, functions: Dictionary = {}
) -> int:
	changed.clear()
	if run_id == 0:
		return 0
	var key := str(run_id)
	var cursor := int(_cursors.get(key, -1))
	var folded := 0
	for base: int in range(0, events.size() - PugoIds.EVENT_STRIDE + 1, PugoIds.EVENT_STRIDE):
		if int(events[base + PugoIds.EVENT_TICK]) <= cursor:
			continue
		var kind := int(events[base + PugoIds.EVENT_KIND])
		if kind == PugoIds.EVENT_EGGBUCKS_EARNED:
			var amount := int(events[base + PugoIds.EVENT_VALUE])
			var manual := int(events[base + PugoIds.EVENT_ORIGIN]) == PugoIds.ORIGIN_MANUAL
			_add(EGGBUCKS, amount)
			_add(MANUAL_EGGBUCKS if manual else AUTOMATIC_EGGBUCKS, amount)
			_add(MANUAL_OUTCOMES if manual else AUTOMATIC_OUTCOMES, 1)
			var prefix := str(
				FUNCTION_PREFIX.get(
					int(functions.get(int(events[base + PugoIds.EVENT_PART]), PugoIds.DEVICE_NONE)),
					""
				)
			)
			if prefix != "":
				_add(prefix + "_outcomes", 1)
				_add(prefix + ("_manual" if manual else "_automatic"), 1)
			folded += 1
			continue
		for metric: String in METRICS:
			if int(METRICS[metric][0]) == kind:
				_add(metric, 1)
				folded += 1
	if through_tick > cursor:
		_cursors[key] = through_tick
		_dirty = true
	return folded


func value(metric: String) -> int:
	return int(_values.get(metric, 0))


## A Player milestone that is not a simulation event (e.g. a world created).
func count(metric: String) -> void:
	changed.clear()
	_add(metric, 1)


## The Workshop Journal read model: display rows only, no internal ids beyond
## the metric key. `playful` swaps in Pugo's presentation labels.
func journal(playful: bool = true) -> Array[Dictionary]:
	var rows: Array[Dictionary] = [
		{"metric": EGGBUCKS, "label": "Lifetime Eggbucks", "value": value(EGGBUCKS)}
	]
	for metric: String in METRICS:
		rows.append(
			{
				"metric": metric,
				"label": str(METRICS[metric][2 if playful else 1]),
				"value": value(metric)
			}
		)
	return rows


## Persists alongside the world save (the same moment the run's progress is
## saved, so a crash loses neither more nor less than the simulation).
func flush() -> bool:
	if not _dirty:
		return true
	var record := ConfigFile.new()
	record.load(_path)
	for key: String in _values:
		record.set_value(SECTION, key, _values[key])
	var keys: Array = _cursors.keys()
	keys.sort_custom(func(a: String, b: String) -> bool: return int(a) < int(b))
	while keys.size() > MAX_CURSORS:
		_cursors.erase(keys.pop_front())
	if record.has_section(CURSORS):
		record.erase_section(CURSORS)
	for key: String in _cursors:
		record.set_value(CURSORS, key, _cursors[key])
	var saved := record.save(_path) == OK
	_dirty = not saved
	return saved


func _add(metric: String, amount: int) -> void:
	_values[metric] = value(metric) + amount
	_dirty = true
	if not changed.has(metric):
		changed.append(metric)


static func _keys(record: ConfigFile, section: String) -> PackedStringArray:
	return record.get_section_keys(section) if record.has_section(section) else PackedStringArray()
