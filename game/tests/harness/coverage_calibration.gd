class_name CoverageCalibration
extends RefCounted

## Known-truth fixture that qualifies a GDScript coverage collector (COVERAGE-001).
## `exercise()` runs a fixed set of paths; `CALIBRATION` in
## `scripts/gdscript-coverage.mjs` holds the exact expected lines, functions and
## branch arms, so editing this file means editing that expectation too.
##
## See also: /docs/reference/testing.md


class Inner:
	func value() -> int:
		return 7


static func exercise() -> int:
	var calibration := CoverageCalibration.new()
	var total := calibration.branch(true) + calibration.branch(false)
	total += calibration.guard(1) + calibration.guard(-1)
	total += calibration.nested(true, false)
	total += calibration.loop(0) + calibration.loop(3)
	total += calibration.choose(1).length()
	total += calibration.chain(0).length()
	total += calibration.ternary(true)
	total += int(calibration.short_circuit(false, true))
	total += int(calibration.short_circuit(true, true))
	total += calibration.while_loop(2)
	total += calibration.lambda_call()
	for _repeat: int in 3:
		total += Inner.new().value()
	return total


func branch(flag: bool) -> int:
	var total := 0
	if flag:
		total += 1
	else:
		total -= 1
	return total


func guard(value: int) -> int:
	var result := value
	if value < 0:
		result = 0
	return result


func nested(outer: bool, inner: bool) -> int:
	var result := 0
	if outer:
		if inner:
			result = 2
		else:
			result = 1
	return result


func never_called() -> int:
	return 42


func loop(count: int) -> int:
	var sum := 0
	for index: int in count:
		sum += index
	return sum


func choose(value: int) -> String:
	match value:
		0:
			return "zero"
		1:
			return "one"
		_:
			return "other"


func chain(value: int) -> String:
	var label := ""
	if value < 0:
		label = "negative"
	elif value == 0:
		label = "zero"
	else:
		label = "positive"
	return label


func ternary(flag: bool) -> int:
	return 1 if flag else 2


func short_circuit(left: bool, right: bool) -> bool:
	return left and right


func while_loop(count: int) -> int:
	var total := 0
	while total < count:
		total += 1
	return total


func lambda_call() -> int:
	var double := func(x: int) -> int: return x * 2
	return double.call(4)
