class_name LocalServices
extends RefCounted

## Production-shaped service ports with local stub adapters (PLAN stub-first
## rule). Accounts, cloud saves and telemetry have stable contracts now and
## real adapters only after LOCAL-E2E-01 (W07+). No network, SDK or credential.
##
## See also: /docs/architecture/SECURITY.md

enum Status { OK, UNAVAILABLE }

const ACCOUNT_GUEST := "guest"


func account_state() -> String:
	return ACCOUNT_GUEST


## Cloud backup is not connected in local builds; callers keep the local copy.
func save_to_cloud(_project_id: String, _bytes: PackedByteArray) -> Status:
	return Status.UNAVAILABLE


## Product analytics are off until consent and a real sink exist.
func track(_event_name: String, _properties: Dictionary) -> Status:
	return Status.UNAVAILABLE
