class_name ProjectLibrary
extends RefCounted

## Local Project library and run storage (the guest storage adapter; the
## account-backed adapter arrives in W07 behind the same calls). Projects are
## canonical core bytes validated by the core on every load and import. A run
## is saved as one save generation that binds the Project, its run ledger and
## its checkpoint under a SHA-256, so the three can never disagree. Every write
## is atomic and keeps the previous generation as a backup. Loading validates a
## generation through the core, falls back to the backup, and otherwise reports
## the run damaged with the damaged files kept aside; it never silently starts
## the run over (RUN-001). One library-wide record names the single active run.
##
## See also: /docs/reference/godot.md (Persistence), /core/include/pugo/core/project.hpp

enum Recovery { NONE, CURRENT, BACKUP, DAMAGED }

const INDEX_FILE := "library.cfg"
const PROJECT_FILE := "project.bin"
const GENERATION_FILE := "world.gen"
const BACKUP_SUFFIX := ".bak"
const TEMP_SUFFIX := ".tmp"
const DAMAGED_SUFFIX := ".damaged"
const JOURNAL_FILE := "world.journal"
const GENERATION_MAGIC := "PGEN"
const GENERATION_VERSION := 2
const DIGEST_BYTES := 32
## run_id u64, seq u64, tick u64, part u32, port u8, then a 4-byte check.
const JOURNAL_CHECK_BYTES := 4
const JOURNAL_RECORD_BYTES := 8 + 8 + 8 + 4 + 1 + JOURNAL_CHECK_BYTES

var root: String


func _init(library_root: String) -> void:
	root = library_root.trim_suffix("/")
	DirAccess.make_dir_recursive_absolute(root)


## Projects as [{id, name, updated}], newest first.
func list() -> Array[Dictionary]:
	var index := _index()
	var entries: Array[Dictionary] = []
	for id: String in index.get_sections():
		if id == "library":
			continue
		entries.append(
			{
				"id": id,
				"name": str(index.get_value(id, "name", "")),
				"updated": int(index.get_value(id, "updated", 0))
			}
		)
	entries.sort_custom(
		func(a: Dictionary, b: Dictionary) -> bool: return int(a["updated"]) > int(b["updated"])
	)
	return entries


## Saves validated Project bytes under a new id; "" when the core rejects them.
func create(bytes: PackedByteArray, now_unix: int) -> String:
	var check := PugoProject.new()
	if check.load_bytes(bytes) != PugoIds.REASON_OK:
		return ""
	var index := _index()
	var next := int(index.get_value("library", "next_id", 1))
	var id := "p%d" % next
	index.set_value("library", "next_id", next + 1)
	_write_index(index)
	return id if save_project(id, bytes, now_unix) else ""


## Imports exported bytes as a new Project (untrusted input: the core validates).
func import_bytes(bytes: PackedByteArray, now_unix: int) -> String:
	return create(bytes, now_unix)


func save_project(id: String, bytes: PackedByteArray, now_unix: int) -> bool:
	var check := PugoProject.new()
	if check.load_bytes(bytes) != PugoIds.REASON_OK:
		return false
	DirAccess.make_dir_recursive_absolute(_dir(id))
	if not write_atomic(_dir(id) + "/" + PROJECT_FILE, bytes):
		return false
	var index := _index()
	index.set_value(id, "name", str(check.describe()["name"]))
	index.set_value(id, "updated", now_unix)
	return _write_index(index)


## The Project's bytes, falling back to the backup if the main copy is damaged.
func load_project(id: String) -> PackedByteArray:
	for path: String in [
		_dir(id) + "/" + PROJECT_FILE, _dir(id) + "/" + PROJECT_FILE + BACKUP_SUFFIX
	]:
		var bytes := FileAccess.get_file_as_bytes(path)
		if PugoProject.new().load_bytes(bytes) == PugoIds.REASON_OK:
			return bytes
	return PackedByteArray()


func delete_project(id: String) -> void:
	for name: String in [PROJECT_FILE, GENERATION_FILE, JOURNAL_FILE]:
		for suffix: String in ["", BACKUP_SUFFIX, DAMAGED_SUFFIX, BACKUP_SUFFIX + DAMAGED_SUFFIX]:
			DirAccess.remove_absolute(_dir(id) + "/" + name + suffix)
	DirAccess.remove_absolute(_dir(id))
	var index := _index()
	if index.has_section(id):
		index.erase_section(id)
	if active_project() == id:
		index.set_value("library", "active", "")
	_write_index(index)


## Saves the Project and its run as the next coherent save generation.
## `watermark` is the last journaled command already inside `checkpoint`.
## The journal then keeps only what the previous generation (now the backup)
## still needs, so backup + journal recovers as completely as current + journal.
func save_world(
	id: String,
	project: PackedByteArray,
	checkpoint: PackedByteArray,
	ledger: PackedByteArray,
	now_unix: int,
	run_id: int = 0,
	watermark: int = 0
) -> bool:
	if not save_project(id, project, now_unix):
		return false
	var index := _index()
	var generation := int(index.get_value(id, "generation", 0)) + 1
	var previous_watermark := int(index.get_value(id, "watermark", 0))
	var previous_run := int(index.get_value(id, "run_id", run_id))
	if not write_atomic(
		_dir(id) + "/" + GENERATION_FILE,
		encode_generation(generation, project, ledger, checkpoint, run_id, watermark)
	):
		return false
	index.set_value(id, "generation", generation)
	index.set_value(id, "watermark", watermark)
	index.set_value(id, "run_id", run_id)
	var saved := _write_index(index)
	compact_journal(id, run_id, previous_watermark if previous_run == run_id else 0)
	return saved


## {recovery, project, checkpoint, ledger, generation, run_id, watermark,
## journal}. CURRENT and BACKUP carry a core-validated run plus the journaled
## commands that follow it; NONE means the Project never ran; DAMAGED means
## no generation survived validation, its files were kept aside, and the
## Project opens without a run until the player chooses a fresh one.
func load_world(id: String) -> Dictionary:
	var path := _dir(id) + "/" + GENERATION_FILE
	var world := {
		"recovery": Recovery.NONE,
		"project": load_project(id),
		"checkpoint": PackedByteArray(),
		"ledger": PackedByteArray(),
		"generation": 0,
		"run_id": 0,
		"watermark": 0,
		"journal": []
	}
	if not FileAccess.file_exists(path) and not FileAccess.file_exists(path + BACKUP_SUFFIX):
		return world
	var current := _valid_generation(FileAccess.get_file_as_bytes(path))
	if not current.is_empty():
		current["recovery"] = Recovery.CURRENT
		current["journal"] = read_journal(id, int(current["run_id"]), int(current["watermark"]))
		return current
	_set_aside(path)
	var backup := _valid_generation(FileAccess.get_file_as_bytes(path + BACKUP_SUFFIX))
	if not backup.is_empty():
		# The backup becomes the current generation, so the next save rotates it
		# into the backup slot instead of the damaged copy.
		DirAccess.copy_absolute(path + BACKUP_SUFFIX, path)
		var index := _index()
		index.set_value(id, "watermark", int(backup["watermark"]))
		_write_index(index)
		backup["recovery"] = Recovery.BACKUP
		backup["journal"] = read_journal(id, int(backup["run_id"]), int(backup["watermark"]))
		return backup
	_set_aside(path + BACKUP_SUFFIX)
	world["recovery"] = Recovery.DAMAGED
	return world


func clear_world(id: String) -> void:
	for suffix: String in ["", BACKUP_SUFFIX]:
		DirAccess.remove_absolute(_dir(id) + "/" + GENERATION_FILE + suffix)
	DirAccess.remove_absolute(_dir(id) + "/" + JOURNAL_FILE)


## Appends one accepted external command (a press, a reset turn, a release) to
## the run's journal before it can be lost to a crash. False if storage failed:
## the input still happened, but it is not durably acknowledged. On the Web the
## browser persists `user://` asynchronously, so a flushed record is provisional.
func append_journal(id: String, record: PackedByteArray) -> bool:
	var path := _dir(id) + "/" + JOURNAL_FILE
	DirAccess.make_dir_recursive_absolute(_dir(id))
	var file := FileAccess.open(
		path, FileAccess.READ_WRITE if FileAccess.file_exists(path) else FileAccess.WRITE
	)
	if file == null:
		return false
	file.seek_end()
	file.store_buffer(record)
	file.flush()
	var stored := file.get_error() == OK
	file.close()
	return stored


## Journaled commands of `run_id` after sequence `after`, in order, as
## {seq, tick, part, port}. Reading stops at the first incomplete or corrupt
## record (a write torn by a crash), never skipping past it.
func read_journal(id: String, run_id: int, after: int) -> Array[Dictionary]:
	var bytes := FileAccess.get_file_as_bytes(_dir(id) + "/" + JOURNAL_FILE)
	var records: Array[Dictionary] = []
	for base: int in range(0, bytes.size() - JOURNAL_RECORD_BYTES + 1, JOURNAL_RECORD_BYTES):
		var record := decode_journal_record(bytes.slice(base, base + JOURNAL_RECORD_BYTES))
		if record.is_empty():
			break
		if int(record["run_id"]) == run_id and int(record["seq"]) > after:
			records.append(record)
	return records


## Keeps only `run_id` records after `after`; rewritten atomically.
func compact_journal(id: String, run_id: int, after: int) -> void:
	var kept := PackedByteArray()
	for record: Dictionary in read_journal(id, run_id, after):
		kept.append_array(
			encode_journal_record(
				run_id,
				int(record["seq"]),
				int(record["tick"]),
				int(record["part"]),
				int(record["port"])
			)
		)
	write_atomic(_dir(id) + "/" + JOURNAL_FILE, kept)
	DirAccess.remove_absolute(_dir(id) + "/" + JOURNAL_FILE + BACKUP_SUFFIX)


static func encode_journal_record(
	run_id: int, seq: int, tick: int, part: int, port: int
) -> PackedByteArray:
	var buffer := StreamPeerBuffer.new()
	buffer.put_u64(run_id)
	buffer.put_u64(seq)
	buffer.put_u64(tick)
	buffer.put_u32(part)
	buffer.put_u8(port)
	var body := buffer.data_array
	body.append_array(_sha256(body).slice(0, JOURNAL_CHECK_BYTES))
	return body


static func decode_journal_record(bytes: PackedByteArray) -> Dictionary:
	var body := bytes.slice(0, JOURNAL_RECORD_BYTES - JOURNAL_CHECK_BYTES)
	if (
		bytes.size() != JOURNAL_RECORD_BYTES
		or _sha256(body).slice(0, JOURNAL_CHECK_BYTES) != bytes.slice(body.size())
	):
		return {}
	var buffer := StreamPeerBuffer.new()
	buffer.data_array = body
	return {
		"run_id": buffer.get_u64(),
		"seq": buffer.get_u64(),
		"tick": buffer.get_u64(),
		"part": buffer.get_u32(),
		"port": buffer.get_u8()
	}


static func encode_generation(
	generation: int,
	project: PackedByteArray,
	ledger: PackedByteArray,
	checkpoint: PackedByteArray,
	run_id: int = 0,
	watermark: int = 0
) -> PackedByteArray:
	var buffer := StreamPeerBuffer.new()
	buffer.put_data(GENERATION_MAGIC.to_ascii_buffer())
	buffer.put_u16(GENERATION_VERSION)
	buffer.put_u64(generation)
	buffer.put_u64(run_id)
	buffer.put_u64(watermark)
	for part: PackedByteArray in [project, ledger, checkpoint]:
		buffer.put_u32(part.size())
		buffer.put_data(part)
	var body := buffer.data_array
	body.append_array(_sha256(body))
	return body


## The decoded generation, or {} unless its digest, layout and every part
## validate through the core (the checkpoint must restore onto its Project).
static func _valid_generation(bytes: PackedByteArray) -> Dictionary:
	if (
		bytes.size() <= DIGEST_BYTES
		or (
			_sha256(bytes.slice(0, bytes.size() - DIGEST_BYTES))
			!= bytes.slice(bytes.size() - DIGEST_BYTES)
		)
	):
		return {}
	var buffer := StreamPeerBuffer.new()
	buffer.data_array = bytes.slice(0, bytes.size() - DIGEST_BYTES)
	if (
		buffer.get_data(4)[1] != GENERATION_MAGIC.to_ascii_buffer()
		or buffer.get_u16() != GENERATION_VERSION
	):
		return {}
	var generation := buffer.get_u64()
	var run_id := buffer.get_u64()
	var watermark := buffer.get_u64()
	var parts: Array[PackedByteArray] = []
	for _part: int in 3:
		var size := buffer.get_u32()
		if size > buffer.get_available_bytes():
			return {}
		parts.append(buffer.get_data(size)[1] as PackedByteArray)
	var session := PugoSession.new()
	var ledger := PugoLedger.new()
	var valid := (
		buffer.get_available_bytes() == 0
		and session.start(parts[0])
		and ledger.load_bytes(parts[1])
		and session.restore(parts[2])
	)
	return (
		{
			"project": parts[0],
			"ledger": parts[1],
			"checkpoint": parts[2],
			"generation": generation,
			"run_id": run_id,
			"watermark": watermark
		}
		if valid
		else {}
	)


static func _sha256(bytes: PackedByteArray) -> PackedByteArray:
	var context := HashingContext.new()
	context.start(HashingContext.HASH_SHA256)
	context.update(bytes)
	return context.finish()


static func _set_aside(path: String) -> void:
	if FileAccess.file_exists(path):
		DirAccess.remove_absolute(path + DAMAGED_SUFFIX)
		DirAccess.rename_absolute(path, path + DAMAGED_SUFFIX)


## The Project whose run is active ("" for none): at most one at a time.
func active_project() -> String:
	return str(_index().get_value("library", "active", ""))


func set_active_project(id: String) -> bool:
	var index := _index()
	index.set_value("library", "active", id)
	return _write_index(index)


## Atomic replace with one backup generation.
static func write_atomic(path: String, bytes: PackedByteArray) -> bool:
	var temp := FileAccess.open(path + TEMP_SUFFIX, FileAccess.WRITE)
	if temp == null:
		return false
	temp.store_buffer(bytes)
	temp.close()
	if FileAccess.file_exists(path):
		DirAccess.remove_absolute(path + BACKUP_SUFFIX)
		DirAccess.rename_absolute(path, path + BACKUP_SUFFIX)
	return DirAccess.rename_absolute(path + TEMP_SUFFIX, path) == OK


func _dir(id: String) -> String:
	return root + "/" + id


func _index() -> ConfigFile:
	var index := ConfigFile.new()
	index.load(root + "/" + INDEX_FILE)
	return index


func _write_index(index: ConfigFile) -> bool:
	return index.save(root + "/" + INDEX_FILE) == OK
