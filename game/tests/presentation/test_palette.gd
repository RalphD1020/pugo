extends TestCase

## The game palette is the UX specification's shared palette.
##
## See also: /docs/concepts/ux.md


func _init() -> void:
	suite_name = "PALETTE"


func test_named_colors_match_the_ux_tokens() -> void:
	assert_eq(PugoPalette.CANVAS.to_html(false), "f6f1e4", "eggshell canvas")
	assert_eq(PugoPalette.MECHANISM.to_html(false), "ce9949", "golden-orange mechanism")
	assert_eq(PugoPalette.PROTECTION.to_html(false), "39777d", "teal protection")
	assert_eq(PugoPalette.INK.to_html(false), "343a37", "charcoal ink")


func test_ink_reads_on_paper_and_mechanism() -> void:
	assert_true(_contrast(PugoPalette.INK, PugoPalette.CANVAS) >= 4.5, "ink on canvas ≥ 4.5:1")
	assert_true(_contrast(PugoPalette.INK, PugoPalette.PAPER) >= 4.5, "ink on paper ≥ 4.5:1")
	assert_true(
		_contrast(PugoPalette.INK, PugoPalette.MECHANISM) >= 4.5, "ink on mechanism ≥ 4.5:1"
	)
	assert_true(
		_contrast(PugoPalette.INK_MUTED, PugoPalette.CANVAS) >= 4.5, "muted ink on canvas ≥ 4.5:1"
	)
	assert_true(
		_contrast(PugoPalette.PROTECTION, PugoPalette.CANVAS) >= 4.5, "teal on canvas ≥ 4.5:1"
	)


func test_project_clears_to_the_canvas() -> void:
	var clear: Color = ProjectSettings.get_setting(
		"rendering/environment/defaults/default_clear_color"
	)
	assert_eq(
		clear.to_html(false), PugoPalette.CANVAS.to_html(false), "default clear color is eggshell"
	)


static func _luminance(color: Color) -> float:
	var linear := color.srgb_to_linear()
	return 0.2126 * linear.r + 0.7152 * linear.g + 0.0722 * linear.b


static func _contrast(a: Color, b: Color) -> float:
	var first := _luminance(a)
	var second := _luminance(b)
	return (maxf(first, second) + 0.05) / (minf(first, second) + 0.05)
