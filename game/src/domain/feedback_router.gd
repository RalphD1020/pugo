class_name FeedbackRouter
extends RefCounted

## Maps one batch of committed events to presentation cues (COMMISSION-01,
## AUDIO §1). Cues come only from committed outcomes, never from internal
## contacts the reduction removed. One cue per kind per batch, at most
## MAX_CUES, highest priority first; catch-up and restore play nothing, and
## routine catches stay quiet after the first.
##
## See also: /game/src/presentation/feedback/cue_player.gd

const CUE_PRESS := &"press"
const CUE_COUNT := &"count"
const CUE_RELEASE := &"release"
const CUE_CATCH := &"catch"
const CUE_FIRST_CATCH := &"first_catch"
const CUE_CRACK := &"crack"
const CUE_BUSY := &"busy"
const CUE_CHARGE := &"charge"
const CUE_TRAPPED := &"trapped"
const CUE_REPLACED := &"replaced"

const MAX_CUES := 3
## Lower index = higher priority.
const PRIORITY: Array[StringName] = [
	CUE_FIRST_CATCH,
	CUE_CRACK,
	CUE_TRAPPED,
	CUE_PRESS,
	CUE_RELEASE,
	CUE_CATCH,
	CUE_REPLACED,
	CUE_COUNT,
	CUE_BUSY,
	CUE_CHARGE
]

var _caught_once := false


func cues_for(events: PackedInt64Array, catching_up: bool) -> Array[StringName]:
	var cues: Array[StringName] = []
	if catching_up:
		return cues
	for base: int in range(0, events.size() - PugoIds.EVENT_STRIDE + 1, PugoIds.EVENT_STRIDE):
		var cue := _cue_for(int(events[base + PugoIds.EVENT_KIND]))
		if cue != &"" and not cues.has(cue):
			cues.append(cue)
	cues.sort_custom(
		func(a: StringName, b: StringName) -> bool: return PRIORITY.find(a) < PRIORITY.find(b)
	)
	return cues.slice(0, MAX_CUES)


func _cue_for(kind: int) -> StringName:
	match kind:
		PugoIds.EVENT_PRESSED:
			return CUE_PRESS
		PugoIds.EVENT_COUNTED:
			return CUE_COUNT
		PugoIds.EVENT_RELEASED:
			return CUE_RELEASE
		PugoIds.EVENT_ACCEPTED:
			if not _caught_once:
				_caught_once = true
				return CUE_FIRST_CATCH
			return CUE_CATCH
		PugoIds.EVENT_FRACTURED:
			return CUE_CRACK
		PugoIds.EVENT_COUNTER_BUSY:
			return CUE_BUSY
		PugoIds.EVENT_CHARGED:
			return CUE_CHARGE
		PugoIds.EVENT_TRAPPED:
			return CUE_TRAPPED
		PugoIds.EVENT_REPLACED:
			return CUE_REPLACED
	return &""
