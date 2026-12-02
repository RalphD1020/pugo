class_name PugoIds
extends RefCounted

## One home for every integer code shared with the core (core/include/pugo/core).
## GDScript never hardcodes these numbers elsewhere.
##
## See also: /docs/reference/core.md, /core/include/pugo/core/catalog.hpp

# Part kinds (catalog.hpp PartKind; stable K IDs).
const KIND_RAMP := 1
const KIND_BUTTON := 29
const KIND_COUNTER := 33
const KIND_DROPPER := 40
const KIND_CATCHER := 41
const KIND_DISPLAY := 56
const KIND_RESERVOIR := 74

# Ports (catalog.hpp Port).
const PORT_PRESSED := 0
const PORT_INCREMENT := 1
const PORT_RESET := 2
const PORT_COUNT := 3
const PORT_VALUE := 4
const PORT_ACCEPTED := 5
const PORT_RELEASE := 6
const PORT_RELEASED := 7
const PORT_CHARGE := 8
const PORT_SUPPLY := 9
const PORT_POWER := 10
const PORT_HARVEST := 11

# Edit kinds (project.hpp EditKind).
const EDIT_PLACE := 0
const EDIT_MOVE := 1
const EDIT_REMOVE := 2
const EDIT_PARAMS := 3
const EDIT_ADD_LINK := 4
const EDIT_REMOVE_LINK := 5
const EDIT_RENAME_PROJECT := 6
const EDIT_RENAME_PART := 7
const EDIT_CREATE_DEVICE := 8
const EDIT_RENAME_DEVICE := 9
const EDIT_DISSOLVE_DEVICE := 10

# Reasons (project.hpp Reason); 0 means accepted.
const REASON_OK := 0
const REASON_OUT_OF_BOUNDS := 8
const REASON_DROPPER_NOT_ON_LEDGE := 9
const REASON_CATCHER_TOO_HIGH := 10
const REASON_BELOW_FLOOR := 11
const REASON_OVERLAP := 12
const REASON_PROTECTED := 17
const REASON_MALFORMED := 19
const REASON_NOTHING_TO_UNDO := 20
const REASON_RUN_ACTIVE := 21

# Session events (session.hpp EventKind).
const EVENT_PRESSED := 0
const EVENT_COUNT_ADMITTED := 1
const EVENT_COUNTED := 2
const EVENT_COUNTER_BUSY := 3
const EVENT_COUNTER_RESET := 4
const EVENT_RELEASED := 5
const EVENT_RELEASE_REFUSED := 6
const EVENT_ACCEPTED := 7
const EVENT_FRACTURED := 8
const EVENT_REPLACED := 9
const EVENT_SPILL_EXPIRED := 10
const EVENT_CHARGED := 11
const EVENT_UNPOWERED := 12
const EVENT_TRAPPED := 13
const EVENT_RESET_ADMITTED := 14
const EVENT_EGGBUCKS_EARNED := 15

# Event packing from PugoSession.drain_events().
const EVENT_STRIDE := 5
const EVENT_TICK := 0
const EVENT_KIND := 1
const EVENT_PART := 2
const EVENT_VALUE := 3
const EVENT_ORIGIN := 4
const ORIGIN_MANUAL := 0

# Part view packing from PugoSession.parts().
const PART_STRIDE := 12
const PART_ID := 0
const PART_KIND := 1
const PART_VALUE := 2
const PART_MANUAL := 3
const PART_MACHINE := 4
const PART_PENDING := 5
const PART_SOURCE := 6
const PART_STATUS := 7
## Ticks until the part is ready again, and since it last operated (-1: never).
const PART_REARM := 8
const PART_SINCE := 9
## A register's remaining zeroing ticks, and its lifetime advance (never reset).
const PART_ZEROING := 10
const PART_LIFETIME := 11

# Body packing from PugoSession.bodies().
const BODY_STRIDE := 6
const ROLE_EGG := 0

# Spill packing from PugoSession.spills().
const SPILL_STRIDE := 6

# Dropper source states (session.hpp SourceState).
const SOURCE_HOLDING := 0
const SOURCE_IN_FLIGHT := 1
const SOURCE_RETURNING := 2
const SOURCE_RECOVERING := 3

# Run statistics from PugoSession.stats() (session.hpp RunStats).
const STAT_RELEASES := 0
const STAT_JOURNEYS := 1
const STAT_FRACTURES := 2
const STAT_HARVESTED := 3
const STAT_DELIVERED := 4
const STAT_RECOVERY_TICKS := 5
const STAT_TRAPPED := 6

# Eggbucks ledger fields (PugoSession.economy).
const ECON_BALANCE := 0
const ECON_EARNED := 1
const ECON_SPENT := 2
const ECON_REFUNDED := 3

# Per-Device statistics (PugoSession.device_stats), stride DEVICE_STAT_STRIDE.
const DEVICE_STAT_STRIDE := 5
const DEVICE_STAT_ID := 0
const DEVICE_STAT_MANUAL := 1
const DEVICE_STAT_AUTOMATIC := 2
const DEVICE_STAT_MANUAL_EGGBUCKS := 3
const DEVICE_STAT_AUTOMATIC_EGGBUCKS := 4

# Device functional contracts (core DeviceFunction).
const DEVICE_NONE := 0
const DEVICE_COUNTER := 1
const DEVICE_JOURNEY := 2

# Commissioning status bits (session.hpp kBuilt…kAlive).
const STATUS_BUILT := 1
const STATUS_LINKED := 2
const STATUS_READY := 4
const STATUS_WORKING := 8
const STATUS_ALIVE := 16
const STATUS_SUSPECTED := 32

# Admission (session.hpp Admission).
const ADMISSION_ACCEPTED := 0
const ADMISSION_NOT_MANUAL := 2

# Templates (templates.hpp TemplateId) and lessons (lesson.hpp LessonId).
const TEMPLATE_BLANK := 0
const TEMPLATE_CLICKER := 1
const TEMPLATE_JOURNEY := 2
const TEMPLATE_STARTER := 3
const LESSON_HELLO_PUGO := 1

# Board geometry (catalog.hpp): one fine cell is 3 mm, 12 make a macro cell.
const FINE_CELL_METERS := 0.003
const FINE_PER_MACRO := 12
# Canonical simulation rate (world.hpp kTickRate).
const TICK_RATE := 60
## A counter's ratchet rearm interval (core kIndexTicks).
const INDEX_TICKS := 5
## A register's zeroing stroke (core kZeroTicks).
const ZERO_TICKS := 12
