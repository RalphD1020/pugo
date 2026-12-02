class_name PugoPage
extends MarginContainer

## A full screen's page inset, refitted whenever the window changes. The
## canvas stretch keeps logical sizes constant, so the physical window decides
## between compact and roomy spacing (PugoTheme.page_margin).
##
## See also: /game/src/presentation/theme/pugo_theme.gd


func _init() -> void:
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	PugoTheme.fit_page(self, Vector2(PugoTheme.COMPACT_BELOW, PugoTheme.COMPACT_BELOW))


func _ready() -> void:
	get_viewport().size_changed.connect(refit)
	refit()


func refit() -> void:
	PugoTheme.fit_page(self, Vector2(get_window().size))
