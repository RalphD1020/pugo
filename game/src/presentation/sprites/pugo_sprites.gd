class_name PugoSprites
extends RefCounted

## The three authored gameplay illustrations, and the only raster art the
## product allows (ART-001): Pugo the quail, the egg and the primary marble.
## Every other visual is procedural Godot geometry. Each texture is trimmed to
## its silhouette, so presentation maps a payload's physical size onto the
## full texture bounds; physical sizes belong to the simulation, never here.
##
## Provenance: res://assets/sprites/sprites.json
##
## Implements: /spec/invariants.md#art-001
## See also: /docs/reference/assets.md

const PUGO := "res://assets/sprites/pugo/pugo.png"
const EGG := "res://assets/sprites/egg/egg.png"
const MARBLE := "res://assets/sprites/marble/marble.png"
const ALL: PackedStringArray = [PUGO, EGG, MARBLE]


## The registered texture at `path`, or null for any other path.
static func texture(path: String) -> Texture2D:
	if not ALL.has(path):
		return null
	return load(path) as Texture2D
