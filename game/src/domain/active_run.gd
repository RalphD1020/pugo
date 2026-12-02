class_name ActiveRun
extends RefCounted

## One open Project and its simulation run (RUN-ACTIVE-01). A Project is one
## persistent run: it starts once and is never reset or rebuilt from tick
## zero (RUN-001). The run advances to the ledger's eligible target tick in
## bounded chunks: live play steps a frame's worth, and returning after time
## away catches up visibly over several frames rather than in one unbounded
## step. Construction edits go through the core editor, which refuses them
## while the run is active; a paused edit continues the same run with
## compatible state (PugoSession.adopt).
##
## See also: /core/include/pugo/core/run_ledger.hpp, /core/include/pugo/core/session.hpp

## Upper bound on ticks evaluated per call (10 simulated seconds).
const MAX_TICKS_PER_CALL := 600

var project_id := ""
var project := PugoProject.new()
var session := PugoSession.new()
var ledger := PugoLedger.new()
## True once the run has ever been started.
var started := false
## How the saved run was recovered (ProjectLibrary.Recovery). DAMAGED keeps
## the run protected: it never resumes, and the design continues only as a
## new Project.
var recovery := ProjectLibrary.Recovery.NONE
## The run's identity in the input journal (a new one when the run starts)
## and the next journal sequence number.
var run_id := 0
var next_seq := 1
## Where accepted external commands are journaled; null for lessons.
var journal: ProjectLibrary = null


## Opens a loaded world ({project, ledger, checkpoint, recovery, run_id,
## watermark, journal}, as from ProjectLibrary.load_world); false if the core
## rejects the Project. A saved run that does not restore exactly is reported
## DAMAGED, never restarted. Journaled commands after the checkpoint are
## replayed at their original ticks, so no acknowledged input is lost.
func open(id: String, world: Dictionary, journal_library: ProjectLibrary = null) -> bool:
	journal = journal_library
	var bytes: PackedByteArray = world.get("project", PackedByteArray())
	if project.load_bytes(bytes) != PugoIds.REASON_OK:
		return false
	project_id = id
	session = PugoSession.new()
	session.start(bytes)
	ledger = PugoLedger.new()
	recovery = int(world.get("recovery", ProjectLibrary.Recovery.NONE)) as ProjectLibrary.Recovery
	var checkpoint: PackedByteArray = world.get("checkpoint", PackedByteArray())
	var saved_ledger: PackedByteArray = world.get("ledger", PackedByteArray())
	started = false
	if not saved_ledger.is_empty():
		if ledger.load_bytes(saved_ledger) and session.restore(checkpoint):
			started = true
			run_id = int(world.get("run_id", 0))
			next_seq = int(world.get("watermark", 0)) + 1
			for record: Dictionary in world.get("journal", []):
				_replay(record)
		else:
			ledger = PugoLedger.new()
			session.start(bytes)
			recovery = ProjectLibrary.Recovery.DAMAGED
	project.set_run_active(ledger.is_active())
	return true


## One external simulation command (a live actuation: press, release, reset
## turn). It is admitted at the session's next tick, exactly as automatic
## inputs are, and journaled before anything can lose it. Returns the core's
## admission code; refused commands are not journaled.
func submit(part_id: int, port: int) -> int:
	var tick := session.tick()
	var admission := session.submit(part_id, port)
	if admission == PugoIds.ADMISSION_ACCEPTED and journal != null and project_id != "" and started:
		journal.append_journal(
			project_id, ProjectLibrary.encode_journal_record(run_id, next_seq, tick, part_id, port)
		)
		next_seq += 1
	return admission


## The last journaled command already inside the current session state.
func watermark() -> int:
	return next_seq - 1


func _replay(record: Dictionary) -> void:
	var owed := int(record["tick"]) - session.tick()
	if owed > 0:
		session.step(owed)
	session.submit(int(record["part"]), int(record["port"]))
	next_seq = int(record["seq"]) + 1


## A new run identity: older journal records belong to another run and are
## ignored, then compacted away by the next save.
func _begin_journal(now_micros: int) -> void:
	# Strictly increasing and never 0 (0 means "no personal run"), even when two
	# runs begin in the same microsecond or the clock stalls.
	run_id = maxi(now_micros, run_id + 1)
	next_seq = 1


## Whether the saved run was lost: it can never resume, and the design
## continues only as a new Project or is deleted.
func is_protected() -> bool:
	return recovery == ProjectLibrary.Recovery.DAMAGED and not started


func is_running() -> bool:
	return ledger.is_active()


## Begins the run of a Project that has never run; a protected run never
## begins again.
func start(now_micros: int) -> void:
	if is_protected():
		return
	_begin_journal(now_micros)
	ledger.start(now_micros)
	started = true
	project.set_run_active(true)


func pause(now_micros: int) -> void:
	ledger.pause(now_micros)
	project.set_run_active(false)


## Resumes (or first starts) the run; a protected run stays stopped.
func resume(now_micros: int) -> void:
	if not started:
		start(now_micros)
		return
	ledger.resume(now_micros)
	project.set_run_active(true)


## Ticks still owed to the run at `now_micros`.
func backlog(now_micros: int) -> int:
	return maxi(0, ledger.target_tick(now_micros) - session.tick())


## Steps at most MAX_TICKS_PER_CALL toward the eligible target; returns the
## events committed by those ticks.
func advance(now_micros: int) -> PackedInt64Array:
	var owed := mini(backlog(now_micros), MAX_TICKS_PER_CALL)
	if owed > 0:
		session.step(owed)
	return session.drain_events()


## A construction edit: refused while running; when paused, the run continues
## on the new revision with compatible state carried over.
func edit(change: Dictionary) -> Dictionary:
	var result: Dictionary = project.apply_edit(change)
	if int(result["reason"]) == PugoIds.REASON_OK:
		_recompile()
	return result


func undo() -> int:
	var reason := project.undo()
	if reason == PugoIds.REASON_OK:
		_recompile()
	return reason


func redo() -> int:
	var reason := project.redo()
	if reason == PugoIds.REASON_OK:
		_recompile()
	return reason


func _recompile() -> void:
	var next := PugoSession.new()
	next.start(project.to_bytes())
	next.adopt(session)
	session = next
