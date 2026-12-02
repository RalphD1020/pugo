class_name NarrativeMessage
extends RefCounted

## One banner message from the NarrativeDirector. Only Pugo's lines carry a
## speaker; the game's own text has none.
##
## See also: /game/src/domain/narrative_director.gd

var speaker: StringName
var category: String
var text: String


func _init(message_speaker: StringName, message_category: String, message_text: String) -> void:
	speaker = message_speaker
	category = message_category
	text = message_text
