class_name PugoPresenter
extends Node2D

## Pugo on the shelf (AVATAR stage A): the one authored PNG animated by
## whole-sprite transforms, plus procedural expression symbols and accessory
## drawings attached to the moving pivot, until layered rig art exists.
## VisualPivot sits at the feet so squash and tilt feel grounded; ReleasePoint
## lives outside the animated hierarchy because release geometry is canonical,
## never the sprite. Clips play only for PresentationDirector cues; motion
## policy scales them (Gentle halves amplitude, Minimal keeps a still pose and
## the expression symbol). Hiding the avatar never moves or stops a release.
##
## See also: /game/src/domain/presentation_director.gd, /game/src/domain/avatar_profile.gd

const IDLE := &"idle"
## Normalized art anchors (u, v from the PNG's top-left).
const SOCKET_HEAD := Vector2(0.5, 0.33)
const SOCKET_EYE_LEFT := Vector2(0.40, 0.53)
const SOCKET_EYE_RIGHT := Vector2(0.61, 0.53)
const SOCKET_NECK := Vector2(0.5, 0.67)
const SOCKET_CHEST_LEFT := Vector2(0.38, 0.74)
const SOCKET_CHEST_RIGHT := Vector2(0.62, 0.73)
const SOCKET_SYMBOL := Vector2(0.80, 0.22)

## Cue -> [length, keys, symbol, follow-up]. Keys: [t, scale_x, scale_y,
## rotation, lift] with lift a fraction of the sprite height (negative = up).
const CLIPS := {
	PresentationDirector.GREET:
	[0.6, [[0.0, 1, 1, 0, 0], [0.2, 1.02, 1.02, 0.12, -0.01], [0.6, 1, 1, 0, 0]], "", &""],
	PresentationDirector.ACKNOWLEDGE:
	[0.35, [[0.0, 1, 1, 0, 0], [0.15, 1.03, 0.97, 0, 0.01], [0.35, 1, 1, 0, 0]], "", &""],
	PresentationDirector.EXPLAIN:
	[0.5, [[0.0, 1, 1, 0, 0], [0.2, 1.02, 1.02, 0.08, 0], [0.5, 1.01, 1.01, 0.06, 0]], "", &""],
	PresentationDirector.DOUBTFUL:
	[0.6, [[0.0, 1, 1, 0, 0], [0.25, 1, 1, -0.14, 0], [0.6, 1, 1, -0.1, 0]], "question", &""],
	PresentationDirector.SURPRISE:
	[
		0.45,
		[[0.0, 1, 1, 0, 0], [0.12, 0.96, 1.08, 0, -0.04], [0.45, 0.98, 1.05, 0, -0.03]],
		"exclaim",
		PresentationDirector.PROFESSIONAL_RESET
	],
	PresentationDirector.PROUD:
	[0.8, [[0.0, 1, 1, 0, 0], [0.3, 1.05, 1.05, 0, -0.02], [0.8, 1, 1, 0, 0]], "sparkle", &""],
	PresentationDirector.PROFESSIONAL_RESET:
	[0.25, [[0.0, 1.02, 0.99, 0.04, 0], [0.12, 0.99, 1.01, -0.02, 0], [0.25, 1, 1, 0, 0]], "", &""],
	PresentationDirector.RELEASE_EGG:
	[0.3, [[0.0, 1, 1, 0, 0], [0.1, 1.06, 0.92, 0, 0.01], [0.3, 1, 1, 0, 0]], "", &""],
	PresentationDirector.CATCH_SUCCESS:
	[0.4, [[0.0, 1, 1, 0, 0], [0.15, 1, 1, 0.1, 0], [0.4, 1, 1, 0, 0]], "", &""],
	PresentationDirector.EGG_FRACTURE:
	[
		0.7,
		[
			[0.0, 1, 1, 0, 0],
			[0.08, 0.96, 1.04, 0, -0.01],
			[0.35, 1.02, 0.94, -0.1, 0.02],
			[0.7, 1, 1, 0, 0]
		],
		"sweat",
		&""
	],
	PresentationDirector.MASTER_TRAPPED:
	[0.5, [[0.0, 1, 1, 0, 0], [0.25, 1, 1, 0.18, 0], [0.5, 1, 1, 0, 0]], "question", &""],
	PresentationDirector.REPLACEMENT_READY:
	[0.35, [[0.0, 1, 1, 0, 0], [0.15, 0.98, 1.04, 0, -0.01], [0.35, 1, 1, 0, 0]], "", &""],
	PresentationDirector.DEVICE_ALIVE:
	[
		0.7,
		[
			[0.0, 1, 1, 0, 0],
			[0.2, 0.97, 1.06, 0, -0.06],
			[0.45, 1.04, 0.97, 0, 0],
			[0.7, 1, 1, 0, 0]
		],
		"sparkle",
		PresentationDirector.PROFESSIONAL_RESET
	],
	PresentationDirector.FIRST_AUTOMATION:
	[
		1.2,
		[
			[0.0, 1, 1, 0, 0],
			[0.15, 1, 1, 0.15, 0],
			[0.3, 1, 1, 0, 0],
			[0.45, 0.96, 1.08, 0, -0.05],
			[0.9, 1.03, 1.02, 0, -0.02],
			[1.2, 1, 1, 0, 0]
		],
		"exclaim",
		PresentationDirector.PROFESSIONAL_RESET
	],
	PresentationDirector.PAUSED:
	[0.6, [[0.0, 1, 1, 0, 0], [0.3, 1.02, 0.97, 0, 0.01], [0.6, 1.01, 0.98, 0, 0.01]], "dots", &""],
	PresentationDirector.RESUMED:
	[0.3, [[0.0, 1, 1, 0, 0], [0.12, 0.99, 1.03, 0, -0.01], [0.3, 1, 1, 0, 0]], "", &""],
	PresentationDirector.LESSON_COMPLETE:
	[
		1.2,
		[
			[0.0, 1, 1, 0, 0],
			[0.3, 1.04, 0.95, 0, 0.03],
			[0.6, 1.03, 1.03, 0, -0.02],
			[1.2, 1, 1, 0, 0]
		],
		"sparkle",
		PresentationDirector.PROFESSIONAL_RESET
	],
	PresentationDirector.ACHIEVEMENT_UNLOCKED:
	[0.6, [[0.0, 1, 1, 0, 0], [0.2, 1.03, 1.03, 0.08, -0.01], [0.6, 1, 1, 0, 0]], "sparkle", &""],
	PresentationDirector.WARDROBE_EQUIP:
	[0.5, [[0.0, 1, 1, 0, 0], [0.2, 0.92, 1.02, 0, 0], [0.5, 1, 1, 0, 0]], "sparkle", &""],
}
const MOTION_AMPLITUDE := {
	AvatarProfile.Motion.STANDARD: 1.0,
	AvatarProfile.Motion.GENTLE: 0.5,
	AvatarProfile.Motion.MINIMAL: 0.0
}

var pivot := Node2D.new()
var sprite := Sprite2D.new()
var accessories := AccessoryLayer.new()
var symbol := ExpressionSymbol.new()
var release_point := Marker2D.new()
var player := AnimationPlayer.new()
var motion := AvatarProfile.Motion.STANDARD
## The follow-up queued behind the current clip (a comic beat), if any.
var _follow := &""


func _ready() -> void:
	pivot.name = "VisualPivot"
	sprite.name = "PugoSprite"
	sprite.texture = PugoSprites.texture(PugoSprites.PUGO)
	sprite.offset = Vector2(0, -sprite.texture.get_height() * 0.5)
	pivot.add_child(sprite)
	accessories.name = "Accessories"
	accessories.art_size = sprite.texture.get_size()
	pivot.add_child(accessories)
	symbol.name = "ExpressionSymbol"
	symbol.position = socket(SOCKET_SYMBOL, sprite.texture.get_size())
	symbol.unit = sprite.texture.get_height() * 0.06
	pivot.add_child(symbol)
	add_child(pivot)
	release_point.name = "ReleasePoint"
	add_child(release_point)
	player.name = "AnimationPlayer"
	add_child(player)
	player.animation_finished.connect(_on_finished)
	set_motion(motion)


## A point on the art in pivot space from normalized (u, v) art coordinates.
static func socket(uv: Vector2, art: Vector2) -> Vector2:
	return Vector2((uv.x - 0.5) * art.x, (uv.y - 1.0) * art.y)


## Places Pugo with its feet at `feet` and a sprite height of `height` pixels.
func place(feet: Vector2, height: float) -> void:
	position = feet
	if sprite.texture != null:
		var factor := height / float(sprite.texture.get_height())
		scale = Vector2(factor, factor)


## Rebuilds the clip library at the policy's amplitude (presentation only).
func set_motion(policy: AvatarProfile.Motion) -> void:
	motion = policy
	var amplitude: float = MOTION_AMPLITUDE[policy]
	var height := float(sprite.texture.get_height()) if sprite.texture != null else 1.0
	var library := AnimationLibrary.new()
	library.add_animation(
		IDLE,
		_clip(
			4.0,
			[[0.0, 1, 1, 0, 0], [2.0, 1.02, 0.98, 0, 0], [4.0, 1, 1, 0, 0]],
			amplitude,
			height,
			true
		)
	)
	for cue: StringName in CLIPS:
		var spec: Array = CLIPS[cue]
		library.add_animation(cue, _clip(float(spec[0]), spec[1], amplitude, height, false))
	if player.has_animation_library(&""):
		player.remove_animation_library(&"")
	player.add_animation_library(&"", library)
	player.play(IDLE)


## Performs a director cue: the clip (truncating any decorative one), its
## expression symbol, and its queued follow-up. Unknown cues are ignored.
func perform(cue: StringName) -> bool:
	if not CLIPS.has(cue) or not player.has_animation(cue):
		return false
	var spec: Array = CLIPS[cue]
	_follow = spec[3]
	symbol.show_kind(str(spec[2]))
	player.play(cue)
	return true


## Equipped cosmetics, drawn on the moving pivot (appearance only).
func set_appearance(cosmetics: Array[String]) -> void:
	accessories.cosmetics = cosmetics
	accessories.queue_redraw()


## Hides the decorative actor; the canonical release point is untouched.
func set_avatar_visible(shown: bool) -> void:
	pivot.visible = shown


func _on_finished(_name: StringName) -> void:
	var next := _follow
	_follow = &""
	if next != &"" and perform(next):
		return
	symbol.show_kind("")
	player.play(IDLE)


## Keys of [time, scale_x, scale_y, rotation, lift] on the pivot, scaled
## toward neutral by `amplitude`.
static func _clip(
	length: float, keys: Array, amplitude: float, height: float, looping: bool
) -> Animation:
	var clip := Animation.new()
	clip.length = length
	clip.loop_mode = Animation.LOOP_LINEAR if looping else Animation.LOOP_NONE
	var scale_track := clip.add_track(Animation.TYPE_VALUE)
	clip.track_set_path(scale_track, NodePath("VisualPivot:scale"))
	var turn_track := clip.add_track(Animation.TYPE_VALUE)
	clip.track_set_path(turn_track, NodePath("VisualPivot:rotation"))
	var lift_track := clip.add_track(Animation.TYPE_VALUE)
	clip.track_set_path(lift_track, NodePath("VisualPivot:position"))
	for key: Array in keys:
		var at := float(key[0])
		clip.track_insert_key(
			scale_track,
			at,
			Vector2(
				1.0 + (float(key[1]) - 1.0) * amplitude, 1.0 + (float(key[2]) - 1.0) * amplitude
			)
		)
		clip.track_insert_key(turn_track, at, float(key[3]) * amplitude)
		clip.track_insert_key(lift_track, at, Vector2(0.0, float(key[4]) * amplitude * height))
	return clip


## Procedural accessories at the art's sockets (fallback until layered art).
class AccessoryLayer:
	extends Node2D
	var cosmetics: Array[String] = []
	var art_size := Vector2(512, 512)

	func _draw() -> void:
		for cosmetic: String in cosmetics:
			var spec: Dictionary = AvatarProfile.COSMETICS.get(cosmetic, {})
			if spec.is_empty():
				continue
			_draw_shape(str(spec["shape"]), spec["color"])

	func _at(uv: Vector2) -> Vector2:
		return PugoPresenter.socket(uv, art_size)

	func _draw_shape(shape: String, color: Color) -> void:
		var unit := art_size.x
		var ink := PugoPalette.INK
		match shape:
			"helmet":
				var crown := _at(SOCKET_HEAD)
				var dome := PackedVector2Array()
				for step: int in 13:
					var angle := PI + PI * step / 12.0
					dome.append(crown + Vector2(cos(angle) * unit * 0.17, sin(angle) * unit * 0.1))
				draw_colored_polygon(dome, color)
				draw_line(
					crown + Vector2(-unit * 0.2, 0),
					crown + Vector2(unit * 0.2, 0),
					ink,
					unit * 0.012
				)
			"spectacles":
				for eye: Vector2 in [SOCKET_EYE_LEFT, SOCKET_EYE_RIGHT]:
					draw_arc(_at(eye), unit * 0.065, 0, TAU, 24, color, unit * 0.012)
				draw_line(
					_at(SOCKET_EYE_LEFT) + Vector2(unit * 0.065, 0),
					_at(SOCKET_EYE_RIGHT) - Vector2(unit * 0.065, 0),
					color,
					unit * 0.01
				)
			"bow_tie":
				var knot := _at(SOCKET_NECK)
				draw_colored_polygon(
					PackedVector2Array(
						[
							knot,
							knot + Vector2(-unit * 0.08, -unit * 0.04),
							knot + Vector2(-unit * 0.08, unit * 0.04)
						]
					),
					color
				)
				draw_colored_polygon(
					PackedVector2Array(
						[
							knot,
							knot + Vector2(unit * 0.08, -unit * 0.04),
							knot + Vector2(unit * 0.08, unit * 0.04)
						]
					),
					color
				)
				draw_circle(knot, unit * 0.018, color.darkened(0.2))
			"ribbon":
				var rosette := _at(SOCKET_CHEST_LEFT)
				draw_line(
					rosette, rosette + Vector2(-unit * 0.02, unit * 0.07), color, unit * 0.018
				)
				draw_line(rosette, rosette + Vector2(unit * 0.02, unit * 0.07), color, unit * 0.018)
				draw_circle(rosette, unit * 0.03, color)
			"pin":
				draw_circle(_at(SOCKET_CHEST_RIGHT), unit * 0.022, color)
			"badge":
				var center := _at(SOCKET_CHEST_RIGHT)
				draw_circle(center, unit * 0.035, Color.WHITE)
				draw_circle(center, unit * 0.017, color)


## A small nonphysical expression mark beside the head ("!", "?", sparkle,
## worry drop, thinking dots), drawn as shapes so no glyph is required.
class ExpressionSymbol:
	extends Node2D
	## Never teal: teal means padded contact only (UX-001).
	const SWEAT := Color("#9EC3E6")
	var kind := ""
	var unit := 30.0

	func show_kind(next: String) -> void:
		kind = next
		queue_redraw()

	func _draw() -> void:
		var ink := PugoPalette.INK
		match kind:
			"exclaim":
				draw_line(Vector2(0, -unit), Vector2(0, unit * 0.3), ink, unit * 0.25)
				draw_circle(Vector2(0, unit * 0.75), unit * 0.15, ink)
			"question":
				draw_arc(Vector2(0, -unit * 0.4), unit * 0.4, -PI, PI * 0.5, 12, ink, unit * 0.2)
				draw_circle(Vector2(0, unit * 0.75), unit * 0.15, ink)
			"sparkle":
				draw_line(Vector2(0, -unit), Vector2(0, unit), PugoPalette.MECHANISM, unit * 0.18)
				draw_line(Vector2(-unit, 0), Vector2(unit, 0), PugoPalette.MECHANISM, unit * 0.18)
			"sweat":
				draw_circle(Vector2(0, 0), unit * 0.35, SWEAT)
			"dots":
				for index: int in 3:
					draw_circle(Vector2((index - 1) * unit * 0.6, 0), unit * 0.14, ink)
