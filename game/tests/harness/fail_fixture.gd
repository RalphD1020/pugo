extends SceneTree

## TOOL-TEST-001 fixture. Not registered in tests/suite_manifest.json; only `test:tooling`
## runs it. A failing harness result MUST make the gate exit non-zero.


func _initialize() -> void:
	print("FAIL  TOOL-FIXTURE-001")
	print(
		(
			'PUGO_RESULT {"kind":"godot-test","status":"FAIL",'
			+ '"failure_category":"TEST_FAILURE","passed":0,"failed":1,'
			+ '"suites":1,"assertions":1,"errors":1}'
		)
	)
	quit(1)
