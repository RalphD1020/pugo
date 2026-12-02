class_name PresentationDirector
extends RefCounted

## The shared presentation director (PRES): turns committed simulation facts
## and explicit requests into at most one avatar reaction per frame, by
## meaning rather than by subsystem. Priority (lower tier first): direct input
## acknowledgment · master release synchronization · authored lesson beats ·
## verified first successes and completions · incidents · ambient. Routine
## operations get no avatar cue; first successes play once per run; incidents
## wait out a cooldown in presentation wall time; catch-up and replay play
## nothing; Quiet mode keeps only release synchronization and what the player
## asked for. Read-only: it never touches mechanics, economy or progression.
##
## See also: /game/src/presentation/pugo/pugo_presenter.gd, /game/src/domain/narrative_director.gd

const GREET := &"greet"
const ACKNOWLEDGE := &"acknowledge"
const EXPLAIN := &"explain"
const DOUBTFUL := &"doubtful"
const SURPRISE := &"surprise"
const PROUD := &"proud"
const PROFESSIONAL_RESET := &"professional_reset"
const RELEASE_EGG := &"release_egg"
const CATCH_SUCCESS := &"catch_success"
const EGG_FRACTURE := &"egg_fracture"
const MASTER_TRAPPED := &"master_trapped"
const REPLACEMENT_READY := &"replacement_ready"
const DEVICE_ALIVE := &"device_alive"
const FIRST_AUTOMATION := &"first_automation"
const PAUSED := &"paused"
const RESUMED := &"resumed"
const LESSON_COMPLETE := &"lesson_complete"
const ACHIEVEMENT_UNLOCKED := &"achievement_unlocked"
const WARDROBE_EQUIP := &"wardrobe_equip"

## Cue -> priority tier (lower wins).
const TIER := {
	GREET: 0,
	ACKNOWLEDGE: 0,
	WARDROBE_EQUIP: 0,
	RELEASE_EGG: 1,
	REPLACEMENT_READY: 1,
	EXPLAIN: 2,
	DOUBTFUL: 2,
	DEVICE_ALIVE: 3,
	FIRST_AUTOMATION: 3,
	CATCH_SUCCESS: 3,
	LESSON_COMPLETE: 3,
	ACHIEVEMENT_UNLOCKED: 3,
	EGG_FRACTURE: 4,
	MASTER_TRAPPED: 4,
	PAUSED: 5,
	RESUMED: 5,
	SURPRISE: 5,
	PROUD: 5,
	PROFESSIONAL_RESET: 5,
}
## Cues that survive Quiet mode (truthful synchronization only).
const QUIET_SAFE: Array[StringName] = [RELEASE_EGG, REPLACEMENT_READY]
const INCIDENT_COOLDOWN_MS := 45_000
const MAX_REQUESTS := 8
const REQUEST_EXPIRY_MS := 2_500

var quiet := false
## Every cue chosen, oldest first (bounded), for tests and reaction summaries.
var history: Array[StringName] = []
var _requests: Array[Dictionary] = []
## Per run id: last tick observed (replay protection) and milestones played.
var _last_tick: Dictionary = {}
var _played: Dictionary = {}
var _incident_at: Dictionary = {}


## Queues an explicit cue. `solicited` marks direct player interaction (a tap,
## an equip), which Quiet mode still honors.
func request(cue: StringName, now_ms: int, solicited: bool = false) -> void:
	if not TIER.has(cue):
		return
	_requests.append({"cue": cue, "at": now_ms, "solicited": solicited})
	while _requests.size() > MAX_REQUESTS:
		_requests.pop_front()


## Chooses this frame's avatar cue (&"" when nothing should play) from the
## frame's committed events of the visible run plus pending requests.
func select(events: PackedInt64Array, run_id: int, catching_up: bool, now_ms: int) -> StringName:
	var candidates: Array[StringName] = []
	if not catching_up:
		candidates.append_array(_from_events(events, run_id, now_ms))
	else:
		_skip(events, run_id)
	for entry: Dictionary in _requests:
		if (
			now_ms - int(entry["at"]) <= REQUEST_EXPIRY_MS
			and (not quiet or bool(entry["solicited"]))
		):
			candidates.append(entry["cue"])
	_requests.clear()
	var best := &""
	for cue: StringName in candidates:
		if quiet and not QUIET_SAFE.has(cue) and not _solicited(cue):
			continue
		if best == &"" or int(TIER[cue]) < int(TIER[best]):
			best = cue
	if best != &"":
		history.append(best)
		while history.size() > 64:
			history.pop_front()
	return best


func _solicited(cue: StringName) -> bool:
	return int(TIER[cue]) == 0


func _from_events(events: PackedInt64Array, run_id: int, now_ms: int) -> Array[StringName]:
	var found: Array[StringName] = []
	var seen := int(_last_tick.get(run_id, -1))
	for base: int in range(0, events.size() - PugoIds.EVENT_STRIDE + 1, PugoIds.EVENT_STRIDE):
		var tick := int(events[base + PugoIds.EVENT_TICK])
		if tick <= seen:
			continue
		_last_tick[run_id] = maxi(int(_last_tick.get(run_id, -1)), tick)
		var cue := _cue_for(events, base, run_id, now_ms)
		if cue != &"":
			found.append(cue)
	return found


## Catch-up advances the replay cursor without playing anything.
func _skip(events: PackedInt64Array, run_id: int) -> void:
	for base: int in range(0, events.size() - PugoIds.EVENT_STRIDE + 1, PugoIds.EVENT_STRIDE):
		_last_tick[run_id] = maxi(
			int(_last_tick.get(run_id, -1)), int(events[base + PugoIds.EVENT_TICK])
		)


func _cue_for(events: PackedInt64Array, base: int, run_id: int, now_ms: int) -> StringName:
	match int(events[base + PugoIds.EVENT_KIND]):
		PugoIds.EVENT_RELEASED:
			return RELEASE_EGG
		PugoIds.EVENT_REPLACED:
			return REPLACEMENT_READY
		PugoIds.EVENT_ACCEPTED:
			return _once(run_id, CATCH_SUCCESS)
		PugoIds.EVENT_EGGBUCKS_EARNED:
			var manual := int(events[base + PugoIds.EVENT_ORIGIN]) == PugoIds.ORIGIN_MANUAL
			return _once(run_id, DEVICE_ALIVE if manual else FIRST_AUTOMATION)
		PugoIds.EVENT_FRACTURED:
			return _incident(EGG_FRACTURE, now_ms)
		PugoIds.EVENT_TRAPPED:
			return _incident(MASTER_TRAPPED, now_ms)
	return &""


func _once(run_id: int, cue: StringName) -> StringName:
	var key := "%d:%s" % [run_id, cue]
	if _played.has(key):
		return &""
	_played[key] = true
	return cue


func _incident(cue: StringName, now_ms: int) -> StringName:
	if now_ms - int(_incident_at.get(cue, -INCIDENT_COOLDOWN_MS)) < INCIDENT_COOLDOWN_MS:
		return &""
	_incident_at[cue] = now_ms
	return cue
