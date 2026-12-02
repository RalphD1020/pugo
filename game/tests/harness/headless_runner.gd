class_name HeadlessRunner
extends RefCounted

## Runs the behavioral suites and prints one PUGO_RESULT line.
##
## A suite fails when any assertion fails, any case records zero assertions,
## or the suite leaks orphan nodes. `PUGO_SUITE=<name>[,<name>…]` runs only
## those suites. Suites are registered in one manifest
## (`tests/suite_manifest.json`); an unregistered test file never runs, and
## the manifest check in `pnpm test` refuses one.
##
## See also: /docs/reference/testing.md
## See also: /docs/reference/godot.md

const MANIFEST_PATH := "res://tests/suite_manifest.json"


## Every registered suite path, in manifest order.
static func suite_paths() -> PackedStringArray:
	var paths := PackedStringArray()
	var manifest: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(MANIFEST_PATH))
	for registered: Dictionary in manifest["suites"]:
		paths.append(String(registered["path"]))
	return paths


func run() -> int:
	var only := OS.get_environment("PUGO_SUITE")
	var passed := 0
	var failed := 0
	var executed := 0
	var assertions := 0
	for path in suite_paths():
		var script := load(path) as GDScript
		if script == null or not script.can_instantiate():
			print("FAIL  cannot load %s" % path)
			executed += 1
			failed += 1
			continue
		var suite := script.new() as TestCase
		if suite == null:
			print("FAIL  %s does not extend TestCase" % path)
			executed += 1
			failed += 1
			continue
		if only != "" and not only.split(",").has(suite.suite_name):
			continue
		executed += 1
		var orphans_before := _orphan_count()
		var started := Time.get_ticks_msec()
		await suite.run()
		var elapsed := Time.get_ticks_msec() - started
		await _settle()
		var leaked := _orphan_count() - orphans_before
		if leaked > 0:
			suite.failures.append("leaked %d orphan node(s)" % leaked)
			Node.print_orphan_nodes()
		assertions += suite.assertion_count
		if suite.failures.is_empty():
			print(
				(
					"PASS  %s (%d cases, %d assertions, %.1f s)"
					% [
						suite.suite_name,
						suite.case_count,
						suite.assertion_count,
						float(elapsed) / 1000.0
					]
				)
			)
			passed += 1
		else:
			print("FAIL  %s" % suite.suite_name)
			for message in suite.failures:
				print("      - %s" % message)
			failed += 1
	if executed == 0:
		print("FAIL  harness ran zero suites (PUGO_SUITE=%s)" % only)
		_print_result("FAIL", "HARNESS_FAILURE", 0, 1, 0, 0)
		return 1
	var status := "FAIL" if failed > 0 else "PASS"
	print("%d passed, %d failed, %d assertions" % [passed, failed, assertions])
	_print_result(
		status, "TEST_FAILURE" if failed > 0 else "", passed, failed, executed, assertions
	)
	return 1 if failed > 0 else 0


func _print_result(
	status: String, category: String, passed: int, failed: int, suites: int, assertions: int
) -> void:
	var result := {
		"kind": "godot-test",
		"status": status,
		"failure_category": category,
		"passed": passed,
		"failed": failed,
		"suites": suites,
		"assertions": assertions,
		"errors": failed,
	}
	print("PUGO_RESULT %s" % JSON.stringify(result))


func _settle() -> void:
	var tree := Engine.get_main_loop() as SceneTree
	await tree.process_frame
	await tree.process_frame


func _orphan_count() -> int:
	return int(Performance.get_monitor(Performance.OBJECT_ORPHAN_NODE_COUNT))
