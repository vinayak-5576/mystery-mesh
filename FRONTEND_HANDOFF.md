# MysteryMesh — Frontend Handoff Guide (Milestone 5)

This document explains how the Milestone 5 browser frontend should communicate with the local C backend (`mysterymesh_server.exe`) running at `http://127.0.0.1:8080`.

---

## 1. Backend Architecture & Rules

- **Single Local Session**: The C backend maintains one thread-safe `GameState` synchronized with a mutex (`CRITICAL_SECTION` on Windows).
- **Backend Enforces Security & Mode Rules**:
  - Never request or bundle `cases/*.json` in `public/`.
  - In **Player Mode** (`"mode": "player"`), the backend omits candidate intersections, suspect `consistent` flags, hash traces, expression trees, and rejects `/api/graph/bfs`, `/api/graph/dfs`, `/api/graph/components`, and `/api/dsa/*` with `403 FORBIDDEN_IN_PLAYER_MODE`.
  - Locked evidence (`C07`) and sealed epilogue (`C10`) return `403` until legitimately unlocked.

---

## 2. Startup & Investigation Workflow

1. **Initialize / Inspect Session**:
   - `GET /api/cases` -> display case selector if multiple cases exist.
   - `POST /api/case/start` (`{"case_id": "CASE01"}`) -> initializes fresh state and returns `GET /api/state` payload.
   - `GET /api/state` -> render briefing, rules, glossary, mode toggle (`player` / `dsa_lab`), counts, `methods`, and `relation_labels`.

2. **Explore Locations & Collect Evidence**:
   - `GET /api/locations` -> render location tabs (`Bell tower`, `Archive`, `Choir room`), card stubs (`collected: false/true`), and search actions (`ACT_ARCHIVE_DRAWER`).
   - Clicking a search action -> `POST /api/location/action` `{"action_id": "ACT_ARCHIVE_DRAWER"}` -> refreshes locations (`C07` now appears!).
   - Clicking an evidence card -> `POST /api/evidence/inspect` `{"evidence_id": "C01"}` -> displays card `text` (and `hash_trace` if in DSA Lab Mode).
   - `GET /api/evidence/collected` -> populates the player's pinned evidence tray.

3. **Interrogate Suspects & Detect Contradictions**:
   - `GET /api/suspects` -> render suspect dossier cards (`interviewed`, `confronted`; plus `consistent` only in DSA Lab Mode).
   - `POST /api/interrogation/start` `{"suspect_id": "S01"}` -> renders `speaker_line`, `finding_note`, and `choices[]` (disable buttons where `unlocked == false` and show `locked_hint` tooltip).
   - `POST /api/interrogation/choose` `{"node_id": "D_MIRA_ROOT", "choice_index": 0}` -> advances dialogue.
   - **Present Evidence** -> `POST /api/interrogation/present` `{"suspect_id": "S01", "node_id": "D_MIRA_ALIBI", "evidence_id": "C02"}` -> if `matched == true`, show contradiction toast (`finding_text`) and transition to `unlocked_node`!
   - `GET /api/contradictions` -> displays confirmed contradictions and visited suspect statement notes.

4. **Evidence Board, Hypotheses & Graph**:
   - `POST /api/connection/create` `{"evidence_a_id": "C01", "evidence_b_id": "C02", "relation": "places inside"}` -> on `200`, show `consequence`; on `400`, display `error.message` (non-spoiling hint) without changing board.
   - `GET /api/connections` -> render **`validated_links`** and **`explained_misleading`** in separate visual groups.
   - `POST /api/hypothesis/create` / `POST /api/hypothesis/remove` / `GET /api/hypotheses` -> render **`unverified`** hypotheses visually distinct (e.g., dashed/amber notes), clearly separated from validated graph edges!
   - `POST /api/undo` -> undoes last validated link and updates board.
   - `GET /api/graph` -> render Cytoscape.js graph from `nodes[]` (`INCIDENT`, `SUSPECT`, `EVIDENCE`) and `edges[]` (`from`, `to`, `label`).

5. **Accusation & Post-Solve**:
   - `POST /api/accuse` `{"suspect_id": "S03", "method_id": "M01", "cited_link_ids": ["A", "B", "C", "E"]}`
   - If `solved == false`: show `data.message` feedback without revealing culprit.
   - If `solved == true`: call `GET /api/resolution` (safe on browser reload without resubmitting `/api/accuse`) to display `suspect`, `method`, `cited_links`, `epilogue` (`C10`), `walkthrough`, and `statistics`, lock the board read-only, and prepare What-if Analysis in Milestone 5D!

6. **What-if Analysis & DSA Lab Drawer**:
   - `POST /api/mode` `{"mode": "dsa_lab"}` toggles the collapsible **Lab View** drawer without resetting progress.
   - **Lab View endpoints**:
     - `POST /api/graph/bfs` -> animate `data.steps[]` (`ENQUEUE`/`DEQUEUE`, `queue[]`, `queue_front`, `queue_rear`) and highlight `data.path[]`.
     - `POST /api/graph/dfs` & `GET /api/graph/components` -> animate `events[]` (`VISIT`, `SKIP_CYCLE`, `BACKTRACK`) and color-code `components[]`.
     - `GET /api/dsa/hash?key=C05` -> render prime table slots and highlight `probe_sequence[]` (`h1`, `h2`).
     - `GET /api/dsa/stack` -> render undo stack.
     - `GET /api/dsa/expression-tree` -> render tree from nested `data.tree` and highlight `evaluation_trace.steps[]`.
     - `GET /api/dsa/candidates` -> show per-link suspect intersection.
     - `GET /api/dsa/adjacency` -> show singly linked adjacency lists.
   - **What-if Sandbox**: `POST /api/whatif/enter`, `/api/whatif/remove`, `/api/whatif/restore`, `/api/whatif/exit` return `links[]`, `candidates[]`, `proof_satisfied`, `eval_trace`, and `graph` on every toggle.

---

## 3. Sample Request / Response Pairs

**Connect Evidence (`POST /api/connection/create`):**
```json
// Request
{ "evidence_a_id": "C03", "evidence_b_id": "C04", "relation": "matches metal" }

// Response (Player Mode, 200 OK)
{
  "ok": true,
  "data": {
    "accepted": true,
    "link_id": "B",
    "consequence": "Dev, Isha, and Kabir have silver attunements matching the clapper imprint.",
    "message": "Link [B] accepted: Dev, Isha, and Kabir have silver attunements matching the clapper imprint."
  }
}
```

**BFS Shortest Path (`POST /api/graph/bfs` in DSA Lab Mode):**
```json
// Request
{ "source_id": "C03", "destination_id": "S02" }

// Response (200 OK)
{
  "ok": true,
  "data": {
    "status": "PATH_FOUND",
    "found": true,
    "path_length": 3,
    "edge_count": 2,
    "path": ["C03", "C04", "S02"],
    "path_edge_labels": ["matches metal", "consistent with"],
    "visit_order": ["C03", "C04", "INCIDENT", "S02"],
    "steps": [ ... ]
  }
}
```
