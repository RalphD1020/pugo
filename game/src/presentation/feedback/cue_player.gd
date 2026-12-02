class_name CuePlayer
extends Node

## Plays feedback cues on a small fixed voice pool (AUDIO: bounded voices).
## Cue sounds are original assets in res://assets/audio/<cue>.mp3; a missing
## file is silence, never an error. Audio never affects the simulation.
##
## See also: /game/src/domain/feedback_router.gd, /game/assets/audio/audio.json

const AUDIO_DIR := "res://assets/audio/"
const VOICES := 4

var _voices: Array[AudioStreamPlayer] = []
var _streams: Dictionary = {}
var _next := 0


func _ready() -> void:
	for index: int in VOICES:
		var voice := AudioStreamPlayer.new()
		voice.name = "Voice%d" % index
		add_child(voice)
		_voices.append(voice)


## Loads (once) and plays the cue; returns false when it has no sound.
func play(cue: StringName) -> bool:
	var stream := stream_for(cue)
	if stream == null or _voices.is_empty():
		return false
	var voice := _voices[_next]
	_next = (_next + 1) % _voices.size()
	voice.stream = stream
	voice.play()
	return true


func stream_for(cue: StringName) -> AudioStream:
	if not _streams.has(cue):
		var path := AUDIO_DIR + String(cue) + ".mp3"
		_streams[cue] = load(path) as AudioStream if ResourceLoader.exists(path) else null
	return _streams[cue] as AudioStream
