# MysteryMesh — REST API Reference (Milestone 4)

Base URL: **`http://127.0.0.1:8080`** (bound exclusively to localhost)

## Standard Response Envelope

**Success (`200 OK`)**:
```json
{ "ok": true, "data": { ... } }
```

**Error (`400`, `403`, `404`, `405`, `409`, `500`)**:
```json
{ "ok": false, "error": { "code": "ERROR_CODE", "message": "Human-readable details." } }
```

---

## General Endpoints

| Method | Path | Request Body | Description |
|---|---|---|---|
| `GET` | `/api/health` | — | Health status, `active_case_id`, current `mode` |
| `GET` | `/api/cases` | — | Public catalog of valid JSON cases in `cases/` (no private rules/epilogue) |
| `POST` | `/api/case/start` | `{"case_id": "CASE01"}` (optional) | Loads & initializes a case session |
| `GET` | `/api/state` | — | Briefing, rules, glossary, mode, counts, `relation_labels`, `methods` (no `is_correct`); adds `candidates` only in DSA Lab / What-if |
| `POST` | `/api/reset` | `{}` (optional) | Resets current investigation to initial state |
| `POST` | `/api/mode` | `{"mode": "player" \| "dsa_lab"}` | Switches mode without losing investigation progress |

---

## Investigation Endpoints

| Method | Path | Request Body | Description & Restrictions |
|---|---|---|---|
| `GET` | `/api/locations` | — | Locations, accessible evidence stubs (`id`, `title`, `collected`, **no unseen `text`**), and actions (`completed`). Locked `C07` and sealed `C10` are omitted until unlocked. |
| `POST` | `/api/location/action` | `{"action_id": "ACT_ARCHIVE_DRAWER"}` | Executes location search action; returns `unlocked_evidence` stubs. `409` if solved. |
| `GET` | `/api/suspects` | — | Suspect profiles, statements, `interviewed`, `confronted`. Adds `consistent` flag only in DSA Lab Mode. |
| `POST` | `/api/evidence/inspect` | `{"evidence_id": "C01"}` | Inspects accessible card. Returns `403 EVIDENCE_LOCKED` for locked `C07`, `403 EPILOGUE_SEALED` for `C10` before solve, `404` for unknown ID. Adds `hash_trace` only in DSA Lab Mode. |
| `GET` | `/api/evidence/collected` | — | Returns full `text` for discovered evidence only. |

---

## Interrogation & Contradictions

| Method | Path | Request Body | Description |
|---|---|---|---|
| `POST` | `/api/interrogation/start` | `{"suspect_id": "S01"}` | Opens suspect's active dialogue node (`speaker_line`, `finding_note`, `choices[]` with `unlocked` and `locked_hint`, never future node text). Read-only after solve. |
| `POST` | `/api/interrogation/choose` | `{"node_id": "D_MIRA_ROOT", "choice_index": 0}` | Advances dialogue tree. `403 CHOICE_LOCKED` if gated; `409` if solved. |
| `POST` | `/api/interrogation/present` | `{"suspect_id": "S01", "node_id": "D_MIRA_ALIBI", "evidence_id": "C02"}` | Presents discovered evidence (`403` if undiscovered). If contradiction matched, returns `matched: true`, `contradiction_id`, `finding_text`, and `unlocked_node`. |
| `GET` | `/api/contradictions` | — | Lists **confirmed** contradictions and visited suspect statement notes only. |

---

## Evidence Board & Hypotheses

| Method | Path | Request Body | Description |
|---|---|---|---|
| `POST` | `/api/connection/create` | `{"evidence_a_id": "C01", "evidence_b_id": "C02", "relation": "places inside"}` | Validates unordered pair + relation. Returns `link_id` and `consequence` (`400` with non-spoiling hint if rejected; `409` if solved outside What-if). Adds traces/candidates in DSA Lab / What-if. |
| `GET` | `/api/connections` | — | Returns separated `validated_links[]` and `explained_misleading[]`. |
| `POST` | `/api/undo` | `{}` | Pops history stack and rebuilds graph/deductions (`409` if solved outside What-if). |
| `POST` | `/api/hypothesis/create` | `{"evidence_id": "C08", "suspect_id": "S02", "note": "..."}` | Adds unverified hypothesis (`409` if solved or What-if active). Isolated from deductions/graph/verdict. |
| `POST` | `/api/hypothesis/remove` | `{"hypothesis_id": 1}` | Removes hypothesis (`404` if missing, `409` if locked). |
| `GET` | `/api/hypotheses` | — | Lists active unverified hypotheses (`verified: false`). |

---

## Graph & DSA Lab Endpoints

| Method | Path | Request Body / Query | Mode Requirement | Description |
|---|---|---|---|---|
| `GET` | `/api/graph` | — | Any | Visible nodes & edges (`vertex_index` included in DSA Lab / What-if). |
| `POST` | `/api/graph/bfs` | `{"source_id": "C03", "destination_id": "S02"}` | DSA Lab or What-if (`403` in Player) | Shortest path, `visit_order`, `visited[]`, `parents{}`, `queue_capacity`, and `steps[]` with exact circular buffer `queue_slots[]`, `front`, `rear`, `size`. |
| `POST` | `/api/graph/dfs` | `{"start_id": "INCIDENT"}` | DSA Lab or What-if (`403` in Player) | Recursive DFS `visit_order`, `max_depth`, and `events[]`. |
| `GET` | `/api/graph/components` | — | DSA Lab or What-if (`403` in Player) | Connected components, `isolated_count`, and DFS trace. |
| `GET` | `/api/dsa/hash` | `?key=C05` (optional) | DSA Lab only (`403` in Player) | Hash table slots, capacity, `load_factor`, `collision_examples[]`, and `probe_trace`. |
| `GET` | `/api/dsa/stack` | — | DSA Lab only (`403` in Player) | Undo stack items, `top`, `size`, `capacity`. |
| `GET` | `/api/dsa/expression-tree` | — | DSA Lab only (`403` in Player) | Postfix string, nested tree JSON, `operands[]`, `build_steps[]`, and `evaluation_trace` (with `node_path`). |
| `GET` | `/api/dsa/candidates` | — | DSA Lab only (`403` in Player) | Per-link suspect filters (`all_rules[]`), `suspects[]`, progressive `elimination_steps[]`, and remaining candidates. |
| `GET` | `/api/dsa/adjacency` | — | DSA Lab only (`403` in Player) | All vertex adjacency lists with neighbour labels and visibility. |

---

## Game Completion & What-if Analysis

| Method | Path | Request Body | Description |
|---|---|---|---|
| `POST` | `/api/hint` | `{}` | Returns next non-spoiling case hint and increments `hints_used`. |
| `POST` | `/api/accuse` | `{"suspect_id": "S03", "method_id": "M01", "cited_link_ids": ["A","B","C"]}` | Evaluates accusation. `403 UNVALIDATED_LINK` if citing unaccepted links. Only on `SOLVED` reveals `epilogue`, `walkthrough`, and `statistics`. |
| `GET` | `/api/resolution` | — | Read-only endpoint returning `solved`, `suspect`, `method`, `cited_links[]`, `epilogue` (`C10`), `walkthrough`, and `statistics` only after solving (`409 CASE_NOT_SOLVED` otherwise). |
| `GET` | `/api/statistics` | — | Returns `InvestigationStats` and deterministic `report` score breakdown. |
| `GET` | `/api/whatif` | — | Returns active What-if state (`links[]`, `candidates[]`, `original_candidates[]`, `proof_satisfied`, `expression_tree`, `graph`) if sandbox active (`409` otherwise); preserves UI across reloads. |
| `POST` | `/api/whatif/enter` | `{}` | Enters What-if sandbox (`409` if not solved). Snapshots value state without shallow copying pointers. |
| `POST` | `/api/whatif/remove` | `{"link_id": "C"}` | Temporarily removes link in What-if; returns updated `candidates`, `proof_satisfied`, `expression_tree`, `eval_trace`, `graph`, `links[]`. |
| `POST` | `/api/whatif/restore` | `{"link_id": "D"}` | Restores/enables link in What-if (blocked if underlying evidence is undiscovered); returns updated state. |
| `POST` | `/api/whatif/exit` | `{}` | Exits What-if and restores exact solved state. |
