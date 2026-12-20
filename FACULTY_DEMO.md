# MysteryMesh — 5-Minute Faculty Demonstration Script (DSA Viva)

This script walks through a live 5-minute demonstration of **Milestone 5D** using real C11 execution traces streamed from `mysterymesh_server.exe` to the browser UI.

> **Safety Rule:** The **Guided 5-Min Demo** inside **DSA Lab Mode** never modifies or silently overwrites an active player's saved investigation. If starting from scratch, run **Reset / Start Investigation** explicitly or prepare a pre-solved tab beforehand.

---

## Preparation (15 Seconds Before Demo)

1. Build & start the local C server:
   ```powershell
   mingw32-make server
   ```
2. Open `http://127.0.0.1:8080/` in the browser (`1366x768` or `1920x1080`).
3. For demonstrations of **BFS (`C03 -> C04 -> S02`)**, **DFS (`C08-C09` component)**, **Expression Tree**, **Candidate Matrix**, and **What-if Analysis**, either:
   - Have links `A`, `B`, `C`, `E` validated (plus `C07` unlocked in Archives -> Search Secondary Registrar Drawer) and the case solved via `S03 + M01 + [A, B, C]`, **or**
   - Demonstrate Graph/Hash/BFS live on the active board and switch to What-if after solving.
4. Click **DSA Lab** in the left navigation, accept the **DSA Lab Mode** confirmation modal (`POST /api/mode {"mode":"dsa_lab"}`), and click **Presentation Mode** (`F` shortcut) or **Guided 5-Min Demo**.

---

## Minute-by-Minute Live Sequence (5 Minutes)

### Minute 0:00 – 0:45 | 1. Double Hashing & Collision Resolution
- **UI Action**: Open Tab **4. Hash Table** (or Topic 1 in Guided Demo) and click **Show Collision Example (`ACT_ARCHIVE_DRAWER`)**.
- **Backend C Functions**:
  - `src/core/hash.c`: `hash_primary()`, `hash_secondary()`, `hash_table_lookup()`
  - `src/core/game.c`: `game_lookup_id()`
  - `src/web/routes.c` / `src/web/json_response.c`: `GET /api/dsa/hash?key=ACT_ARCHIVE_DRAWER` -> `json_build_hash_table()`
- **Expected Output**:
  - Prime capacity **`M = 59`**, occupied slots **`N = 27`**, load factor **`45.8%`** ($\le 0.50$).
  - Key `ACT_ARCHIVE_DRAWER`: `h1 = 51`, `h2 = 55`.
  - Probe sequence: **`51 -> 47`** (`1` collision at slot `[51]`, hit `ACTION` at `[47]`).
  - Step `Next` (`ArrowRight`) to animate `i = 0` collision vs `i = 1` hit, or test an unknown key (`BAD_KEY`) to demonstrate `UNSUCCESSFUL (MISS)`.

### Minute 0:45 – 1:35 | 2. Undirected Graph & Singly Linked Adjacency Lists
- **UI Action**: Switch to **6. Adjacency Lists** (Topic 2) and select vertex **`C03`** (`[7] C03`).
- **Backend C Functions**:
  - `src/core/graph.c`: `graph_init()`, `graph_add_edge()`, `graph_has_edge()`
  - `src/core/game.c`: `game_rebuild_graph()`
  - `src/web/json_response.c`: `GET /api/dsa/adjacency` -> `json_build_adjacency()`
- **Expected Output**:
  - Displays `[7] C03 -> [8] C04 (matches metal) -> [0] INCIDENT (observed in) -> NULL`.
  - Highlights matching vertex & incident edges simultaneously on the synchronized Cytoscape canvas, showing symmetric undirected storage (`adj_lists[u]` and `adj_lists[v]`).

### Minute 1:35 – 2:30 | 3. BFS Shortest Path & Circular Array Queue
- **UI Action**: Switch to **2. BFS & Queue** (Topic 3). Select **Source: `C03`**, **Destination: `S02`**, click **Run BFS**, then step/play animation (`Play` / `Space` / `ArrowRight`).
- **Backend C Functions**:
  - `src/core/queue.c`: `queue_init()`, `queue_enqueue()`, `queue_dequeue()`, `queue_snapshot()`
  - `src/core/bfs.c`: `bfs_shortest_path()` (marks `visited` **on enqueue**)
  - `src/web/json_response.c`: `POST /api/graph/bfs` -> `json_build_bfs_result()`
- **Expected Output**:
  - Circular buffer renders **`Capacity = 15`** (`queue_slots[0..14]`) with live `FRONT`, `REAR`, and `SIZE` pointers wrapping cleanly.
  - Reconstructed shortest path: **`C03 -> C04 -> S02 (2 edges)`**.
  - Optional quick check: click **Disconnected (Scarf)** preset (`C08 -> INCIDENT`) -> reports `NO_PATH` cleanly without infinite loops.

### Minute 2:30 – 3:15 | 4. Recursive DFS, Backtracking & Connected Components
- **UI Action**: Switch to **3. DFS** (Topic 4), run **All Connected Components** (`GET /api/graph/components`) or **DFS from `INCIDENT`** (`POST /api/graph/dfs`).
- **Backend C Functions**:
  - `src/core/dfs.c`: `dfs_traverse_from()`, `dfs_find_components()`
- **Expected Output**:
  - Explicit **Recursive Call Stack** depth trace (`VISIT`, `SKIP_CYCLE`, `BACKTRACK`, `Max Depth = 7`).
  - Distinct component colors isolating the red herring group **`C08` + `C09`** (`Torn red scarf` & `Rehearsal photograph`) as **Component #2** separate from the main incident graph (**Component #1**).

### Minute 3:15 – 4:10 | 5. History Stack, Binary Expression Tree & Candidate Elimination
- **UI Action**:
  - Briefly show **5. History Stack** (`stack.c`: `stack_push()`, `stack_pop()`, `TOP` pointer + isolated Practice Stack Sandbox for Overflow/Underflow without touching live links).
  - Switch to **7. Expr Tree** (`expression.c`: `expr_build_from_postfix()`, `expr_trace_postfix_build()`, `expr_evaluate_postorder()`): toggle between **Postorder Evaluation** (`A B AND C D OR AND` -> `TRUE` green / `FALSE` red or neutral) and **Postfix Stack Build**, then click leaf **`A`** to show its gameplay meaning.
  - Switch to **8. Candidates** (`deduction.c`: `deduction_recompute_candidates()`): step through progressive `SuspectSet` narrowing down to sole candidate **`Isha (S03)`** while **`E`** stays `Non-Constraining`.

### Minute 4:10 – 5:00 | 6. Post-Solution What-if Counterfactual Sandbox
- **UI Action**: Switch to **9. What-if** (after solving the case with `C07` unlocked and `A, B, C, E` connected).
- **Backend C Functions**:
  - `src/core/game.c`: `game_enter_whatif()`, `game_whatif_remove_link()`, `game_whatif_restore_link()`, `game_exit_whatif()` (`SolvedSnapshot` deep value copy — zero shallow pointer aliases)
  - `src/web/routes.c`: `POST /api/whatif/enter`, `/remove`, `/restore`, `/exit`, `GET /api/whatif`
- **Expected Live Transitions**:
  1. Baseline (`A+B+C` active): **`Isha` (1 candidate)**, Proof `SATISFIED (TRUE)`.
  2. Click **Remove Link** on **`C`**: **`Dev, Isha` (2 candidates)**, Proof `INCOMPLETE (FALSE)`.
  3. Click **Restore/Enable** on **`D`** (requires unlocked `C07`): **`Isha` (1 candidate again!)**, Proof `SATISFIED (TRUE)` — proves alternative route equivalence (`A && B && (C || D)`).
  4. Click **Exit & Restore Solved State**: returns cleanly to untouched original verdict, score, hypotheses, and statistics.
