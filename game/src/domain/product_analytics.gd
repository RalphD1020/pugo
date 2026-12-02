class_name ProductAnalytics
extends RefCounted

## Product analytics contract (ANALYTICS): a versioned allowlist of semantic
## events with typed, bounded properties, gated by consent (off by default) and
## delivered to a local development sink only. No network, SDK or key exists
## in local builds; the hosted PostHog adapter replaces the sink later behind
## the same contract. Analytics never feeds the simulation, never decides an
## outcome, and gameplay never waits on it.
##
## Privacy by construction: string properties must be catalog identifiers
## (lowercase ids), so player text such as Project names can never pass.
##
## See also: /game/src/domain/local_services.gd, /docs/architecture/SECURITY.md

const SCHEMA_VERSION := 1
const MAX_PENDING := 200
const MAX_ID_LENGTH := 64

const CONTEXTS := ["personal_project", "lesson", "challenge"]
const EVIDENCE := ["client_observation", "local_canonical"]

## Event name -> {property: Variant.Type}.
const EVENTS := {
	"project_created": {"starter_family": TYPE_STRING},
	"project_run_started": {"device_count": TYPE_INT},
	"project_run_paused": {"simulation_seconds": TYPE_INT},
	"lesson_started": {"lesson_id": TYPE_STRING, "replay": TYPE_BOOL},
	"lesson_completed": {"lesson_id": TYPE_STRING, "simulation_seconds": TYPE_INT},
	"device_operation_summary":
	{
		"device_family": TYPE_STRING,
		"manual_operations": TYPE_INT,
		"automatic_operations": TYPE_INT,
		"eggbucks_earned": TYPE_INT
	},
	"construction_rejected": {"operation": TYPE_STRING, "reason": TYPE_STRING},
	"achievement_unlocked": {"achievement_id": TYPE_STRING},
	"cosmetic_equipped": {"slot": TYPE_STRING, "cosmetic_id": TYPE_STRING},
}

var consent := false
var build_version := "local"
## The development sink: newest last, bounded.
var pending: Array[Dictionary] = []


## Validates and queues one event. Returns false (and records nothing) without
## consent, for an unknown event, context or evidence source, or for any
## property outside the allowlist or its type.
func record(event_name: String, properties: Dictionary, context: String, evidence: String) -> bool:
	if (
		not consent
		or not EVENTS.has(event_name)
		or not CONTEXTS.has(context)
		or not EVIDENCE.has(evidence)
	):
		return false
	var allowed: Dictionary = EVENTS[event_name]
	for key: String in properties:
		if not allowed.has(key) or typeof(properties[key]) != int(allowed[key]):
			return false
		if typeof(properties[key]) == TYPE_STRING and not is_catalog_id(str(properties[key])):
			return false
	(
		pending
		. append(
			{
				"event": event_name,
				"schema_version": SCHEMA_VERSION,
				"build_version": build_version,
				"context": context,
				"evidence_source": evidence,
				"properties": properties.duplicate(),
			}
		)
	)
	while pending.size() > MAX_PENDING:
		pending.pop_front()
	return true


## Revoking consent clears everything not yet delivered.
func set_consent(enabled: bool) -> void:
	consent = enabled
	if not enabled:
		pending.clear()


static func is_catalog_id(text: String) -> bool:
	if text.is_empty() or text.length() > MAX_ID_LENGTH:
		return false
	for character: String in text:
		if (
			not (character >= "a" and character <= "z")
			and not (character >= "0" and character <= "9")
			and character != "_"
			and character != "."
		):
			return false
	return true
