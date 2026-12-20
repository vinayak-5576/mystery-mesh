# MysteryMesh — JSON Case Schema (`cases/*.json`)

MysteryMesh loads case definitions via [case_loader.c](src/core/case_loader.c) using `cJSON` and validates every field with `case_validate()` in [case_model.c](src/core/case_model.c) before populating fixed-size C arrays.

> **Security**: `cases/` must remain outside any public web root. Never serve raw case JSON files over HTTP.

---

## Top-Level Object

| Field | Type | Required | Notes |
|---|---|---|---|
| `id` | string | Yes | Unique case identifier (e.g. `"CASE01"`) |
| `title` | string | Yes | Display title |
| `incident_label` | string \| null | No | Short label for graph vertex `0` (`"INCIDENT"`) |
| `briefing` | string | Yes | Opening narrative prompt |
| `rules_text` | string | Yes | Investigation ground rules |
| `glossary_text` | string | Yes | Domain term explanations |
| `locations` | array | Yes | Max `MM_MAX_LOCATIONS` (`16`) |
| `location_actions` | array \| null | No | Max `MM_MAX_LOCATION_ACTIONS` (`16`) |
| `suspects` | array | Yes | Max `MM_MAX_SUSPECTS` (`16`), min `1` |
| `evidence` | array | Yes | Max `MM_MAX_EVIDENCE` (`64`), min `1` |
| `relation_labels` | array of strings | Yes | Max `MM_MAX_RELATIONS` (`8`), min `1` |
| `link_rules` | array | Yes | Max `MM_MAX_LINKS` (`32`) |
| `methods` | array | Yes | Max `MM_MAX_METHODS` (`8`), min `1`, **exactly one** `is_correct: true` |
| `pair_hints` | array \| null | No | Max `MM_MAX_PAIR_HINTS` (`16`) |
| `dialogue_nodes` | array \| null | No | Max `MM_MAX_DIALOGUE_NODES` (`64`) |
| `contradictions` | array \| null | No | Max `MM_MAX_CONTRADICTIONS` (`16`) |
| `hints` | array \| null | No | Max `MM_MAX_CASE_HINTS` (`16`) |
| `postfix_proof_expr` | string | Yes | Space-separated postfix tokens (`AND`, `OR`, and `link_rules[].id` leaves) |
| `epilogue_evidence_id` | string \| null | No | Must match an entry in `evidence[]` |
| `solved_walkthrough` | string \| null | No | Revealed only after `VERDICT_SOLVED` |

---

## Element Schemas

### `locations[]`
- `id` (string, unique), `name` (string), `description` (string)

### `location_actions[]`
- `id` (string, unique across global ID table), `location_id` (must exist in `locations[]`), `label` (string), `result_text` (string)

### `suspects[]`
- `id` (string, unique globally), `name` (string), `role` (string), `statement` (string)
- Optional: `background`, `alibi_summary`, `dialogue_root_id` (must exist in `dialogue_nodes[]` if non-null)

### `evidence[]`
- `id` (string, unique globally), `location_id` (must exist in `locations[]`), `title` (string), `text` (string)
- Optional booleans (default `false`): `is_epilogue`, `requires_unlock`
- Optional strings: `unlock_action_id` (required if `requires_unlock == true`, must exist in `location_actions[]`), `locked_hint`

### `link_rules[]`
- `id` (string, unique globally), `evidence_a_id`, `evidence_b_id` (distinct, non-epilogue evidence IDs), `relation_label` (must exist in `relation_labels[]`)
- `constrains_suspects` (bool), `connect_incident_to_a` (bool, defaults to `constrains_suspects`)
- `matching_suspect_ids` (array of valid `suspects[].id` strings)
- `category` (string \| null), `consequence` (string), `missing_hint` (string \| null)

### `methods[]`
- `id` (string, unique globally), `name` (string), `description` (string), `is_correct` (bool; **strictly 1 method may be `true`**)

### `dialogue_nodes[]`
- `id` (string, unique), `suspect_id` (must exist in `suspects[]`), `speaker_line` (string), `finding_note` (string \| null), `is_confrontation_node` (bool)
- `choices[]` (max `MM_MAX_DIALOGUE_CHOICES` = `6`):
  - `label` (string), `next_node_id` (must exist in `dialogue_nodes[]`)
  - `condition_type`: `"none"` | `"evidence_discovered"` | `"node_visited"` | `"contradiction_found"` | `"link_accepted"`
  - `condition_target_id` (string \| null, validated against target table), `locked_hint` (string \| null)

### `contradictions[]`
- `id` (string, unique globally), `suspect_id`, `claim_node_id` (must exist in `dialogue_nodes[]`), `claim_summary`, `evidence_id` (non-epilogue evidence ID), `unlock_node_id` (must exist in `dialogue_nodes[]`), `finding_text`

---

## Validation & Memory Ownership

- Any syntax error, wrong JSON type, array size overflow, duplicate ID (within or across tables), broken ID reference, or malformed/unknown-operand `postfix_proof_expr` causes `case_load_from_json_string()` to free all partially allocated strings via `CaseStringPool` and return `false`.
- Dynamically loaded cases own a `CaseStringPool *owned_pool` freed by `case_free(Case *c)`. Static compiled fixtures (`case_get_thirteenth_chime()`) set `owned_pool = NULL`.
