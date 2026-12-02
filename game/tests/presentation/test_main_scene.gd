extends TestCase

## The exported entry scene boots into the app shell and shows Pugo and the
## wordmark on the welcome screen.
##
## See also: /docs/reference/godot.md


func _init() -> void:
	suite_name = "MAIN-SCENE"


func test_main_scene_is_the_project_entry() -> void:
	assert_eq(
		ProjectSettings.get_setting("application/run/main_scene"),
		"res://src/main/main.tscn",
		"main scene"
	)


func test_main_scene_shows_pugo_and_the_wordmark() -> void:
	var main := (load("res://src/main/main.tscn") as PackedScene).instantiate()
	assert_true(main is PugoApp, "the root is the app shell")
	var tree := Engine.get_main_loop() as SceneTree
	tree.root.add_child(main)
	await await_frames(1)
	var mascot := main.find_child("Mascot", true, false) as TextureRect
	var wordmark := main.find_child("Wordmark", true, false) as Label
	assert_eq(
		mascot.texture.resource_path, PugoSprites.PUGO, "mascot is the registered Pugo sprite"
	)
	assert_eq(wordmark.text, "Pugo", "wordmark text")
	assert_eq((main as Control).theme, PugoTheme.theme(), "one shared theme")
	main.queue_free()
	await await_frames(1)
