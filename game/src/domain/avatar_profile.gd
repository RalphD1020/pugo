class_name AvatarProfile
extends RefCounted

## Pugo's app-level avatar profile (AVATAR): one wardrobe, title and set of
## presentation preferences shared by Home, the Workshop and lessons, persisted
## beside lesson records and never in a simulation snapshot. Cosmetics are
## appearance only: they never change physics, energy, Eggbucks or rewards, and
## they are owned through permanent achievement receipts, never bought.
##
## See also: /game/src/domain/achievements.gd, /game/src/presentation/pugo/pugo_presenter.gd

## Presentation motion policy (presentation only; never touches mechanics).
enum Motion { STANDARD, GENTLE, MINIMAL }

const SECTION := "avatar"

const SLOT_HEAD := "head"
const SLOT_FACE := "face"
const SLOT_NECK := "neck"
const SLOT_CHEST := "chest"
const SLOTS: Array[String] = [SLOT_HEAD, SLOT_FACE, SLOT_NECK, SLOT_CHEST]

## Cosmetic id -> {slot, label, shape, color}. `shape` names a procedural
## drawing in PugoPresenter (fallback art until layered assets exist).
const COSMETICS := {
	"pugo.chest.recruit_ribbon":
	{"slot": SLOT_CHEST, "label": "Recruit ribbon", "shape": "ribbon", "color": Color("#5B7FA6")},
	"pugo.neck.tiny_bow_tie":
	{"slot": SLOT_NECK, "label": "Tiny bow tie", "shape": "bow_tie", "color": Color("#B4473C")},
	"pugo.face.executive_spectacles":
	{
		"slot": SLOT_FACE,
		"label": "Executive spectacles",
		"shape": "spectacles",
		"color": Color("#343A37")
	},
	"pugo.head.safety_helmet":
	{
		"slot": SLOT_HEAD,
		"label": "Little safety helmet",
		"shape": "helmet",
		"color": Color("#CE9949")
	},
	"pugo.chest.golden_lapel_pin":
	{"slot": SLOT_CHEST, "label": "Golden lapel pin", "shape": "pin", "color": Color("#D9A62E")},
	"pugo.chest.omelette_badge":
	{"slot": SLOT_CHEST, "label": "Omelette badge", "shape": "badge", "color": Color("#F2D16B")},
}
## Title id -> label. Titles are cosmetic identifiers, never access gates.
const TITLES := {
	"new_recruit": "New Recruit",
	"junior_eggineer": "Junior Eggineer",
	"automation_assistant": "Automation Assistant",
}
const DEFAULT_TITLE_LABEL := "Junior Executive Desk Bird"

var motion := Motion.STANDARD
## Quiet mode: no unsolicited Pugo speech or flavor reactions. Not a
## production modifier.
var quiet := false
var show_avatar := true
var title := ""
## slot -> cosmetic id ("" = nothing).
var equipped: Dictionary = {}

var _path := ""


func _init(records_path: String) -> void:
	_path = records_path
	var record := ConfigFile.new()
	if record.load(_path) != OK:
		return
	motion = (
		clampi(
			int(record.get_value(SECTION, "motion", Motion.STANDARD)),
			Motion.STANDARD,
			Motion.MINIMAL
		)
		as Motion
	)
	quiet = bool(record.get_value(SECTION, "quiet", false))
	show_avatar = bool(record.get_value(SECTION, "show_avatar", true))
	title = str(record.get_value(SECTION, "title", ""))
	for slot: String in SLOTS:
		equipped[slot] = str(record.get_value(SECTION, "slot_" + slot, ""))


## Equips an owned cosmetic in its slot; refuses unknown or unowned items.
func equip(cosmetic_id: String, owned: Array) -> bool:
	if not COSMETICS.has(cosmetic_id) or not owned.has(cosmetic_id):
		return false
	equipped[str(COSMETICS[cosmetic_id]["slot"])] = cosmetic_id
	return true


func unequip(slot: String) -> void:
	equipped[slot] = ""


## The cosmetics to draw: anything unknown or no longer owned falls back to
## the original look rather than failing.
func appearance(owned: Array) -> Array[String]:
	var shown: Array[String] = []
	for slot: String in SLOTS:
		var cosmetic := str(equipped.get(slot, ""))
		if COSMETICS.has(cosmetic) and owned.has(cosmetic):
			shown.append(cosmetic)
	return shown


func select_title(title_id: String, earned: Array) -> bool:
	if title_id != "" and not (TITLES.has(title_id) and earned.has(title_id)):
		return false
	title = title_id
	return true


func title_label(earned: Array) -> String:
	return str(TITLES[title]) if TITLES.has(title) and earned.has(title) else DEFAULT_TITLE_LABEL


func save() -> bool:
	var record := ConfigFile.new()
	record.load(_path)
	record.set_value(SECTION, "motion", motion)
	record.set_value(SECTION, "quiet", quiet)
	record.set_value(SECTION, "show_avatar", show_avatar)
	record.set_value(SECTION, "title", title)
	for slot: String in SLOTS:
		record.set_value(SECTION, "slot_" + slot, str(equipped.get(slot, "")))
	return record.save(_path) == OK
