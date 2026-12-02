extends TestCase

## ART-001: the three registered sprites load at their recorded sizes, are
## trimmed to their silhouettes, and nothing else is served as one.
##
## See also: /docs/reference/assets.md

const PROVENANCE := "res://assets/sprites/sprites.json"


func _init() -> void:
	suite_name = "SPRITES"


func test_registry_names_exactly_three_sprites() -> void:
	assert_eq(PugoSprites.ALL.size(), 3, "Pugo, egg and marble only")
	assert_true(PugoSprites.ALL.has("res://assets/sprites/pugo/pugo.png"), "Pugo registered")
	assert_true(PugoSprites.ALL.has("res://assets/sprites/egg/egg.png"), "egg registered")
	assert_true(PugoSprites.ALL.has("res://assets/sprites/marble/marble.png"), "marble registered")


func test_each_sprite_loads_at_its_recorded_size() -> void:
	var expected := {
		"res://assets/sprites/pugo/pugo.png": Vector2i(512, 512),
		"res://assets/sprites/egg/egg.png": Vector2i(408, 510),
		"res://assets/sprites/marble/marble.png": Vector2i(503, 512),
	}
	for path: String in expected:
		var texture := PugoSprites.texture(path)
		assert_ne(texture, null, "%s loads" % path)
		assert_eq(Vector2i(texture.get_size()), expected[path], "%s size" % path)


func test_provenance_records_every_registered_sprite() -> void:
	var record: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(PROVENANCE))
	var paths := PackedStringArray()
	for sprite: Dictionary in record["sprites"]:
		paths.append(String(sprite["path"]))
		var texture := PugoSprites.texture(String(sprite["path"]))
		var size: Array = sprite["size"]
		assert_eq(
			Vector2i(texture.get_size()),
			Vector2i(int(size[0]), int(size[1])),
			"%s matches its record" % sprite["id"]
		)
	paths.sort()
	var registered := PugoSprites.ALL.duplicate()
	registered.sort()
	assert_eq(paths, registered, "provenance and registry list the same sprites")


func test_payloads_are_trimmed_to_their_silhouettes() -> void:
	for path: String in [PugoSprites.EGG, PugoSprites.MARBLE]:
		var image := PugoSprites.texture(path).get_image()
		var bounds := image.get_used_rect()
		assert_eq(bounds.size, image.get_size(), "%s silhouette fills the texture" % path)
		assert_eq(image.get_pixel(0, 0).a8, 0, "%s corner is transparent" % path)


func test_egg_has_the_physical_benchmark_proportions() -> void:
	# The benchmark egg is 24 mm wide and 30 mm tall (exact 4:5).
	var size := Vector2i(PugoSprites.texture(PugoSprites.EGG).get_size())
	assert_eq(size.x * 30, size.y * 24, "egg texture is exactly 24:30")
	var record: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(PROVENANCE))
	for sprite: Dictionary in record["sprites"]:
		if sprite["id"] == "egg":
			var physical: Array = sprite["physical_mm"]
			assert_eq(
				Vector2i(int(physical[0]), int(physical[1])),
				Vector2i(24, 30),
				"provenance records the benchmark size"
			)


func test_mascot_is_square_with_a_transparent_frame() -> void:
	var image := PugoSprites.texture(PugoSprites.PUGO).get_image()
	assert_eq(image.get_width(), image.get_height(), "mascot is square")
	assert_eq(image.get_pixel(0, 0).a8, 0, "top-left corner is transparent")
	assert_eq(
		image.get_pixel(image.get_width() - 1, image.get_height() - 1).a8,
		0,
		"bottom-right corner is transparent"
	)


func test_unregistered_paths_are_refused() -> void:
	assert_eq(PugoSprites.texture("res://icon.svg"), null, "an unregistered path is not a sprite")
	assert_eq(PugoSprites.texture(""), null, "an empty path is not a sprite")
