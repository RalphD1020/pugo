extends TestCase

## The exported entry scene boots and shows Pugo and the wordmark.
##
## See also: /docs/reference/godot.md


func _init() -> void:
	suite_name = "MAIN-SCENE"


func test_main_scene_is_the_project_entry() -> void:
	assert_eq(ProjectSettings.get_setting("application/run/main_scene"), "res://src/main/main.tscn", "main scene")


func test_main_scene_shows_pugo_and_the_wordmark() -> void:
	var main := (load("res://src/main/main.tscn") as PackedScene).instantiate()
	var tree := Engine.get_main_loop() as SceneTree
	tree.root.add_child(main)
	await await_frames(1)
	var mascot := main.get_node("Center/Stack/Mascot") as TextureRect
	var wordmark := main.get_node("Center/Stack/Wordmark") as Label
	assert_eq(mascot.texture.resource_path, PugoSprites.PUGO, "mascot is the registered Pugo sprite")
	assert_true(mascot.size.x >= 192.0 and mascot.size.y >= 192.0, "mascot keeps its minimum size")
	assert_eq(wordmark.text, "Pugo", "wordmark text")
	assert_eq(wordmark.get_theme_color("font_color").to_html(false), PugoPalette.INK.to_html(false), "wordmark is charcoal ink")
	main.queue_free()
	await await_frames(1)
