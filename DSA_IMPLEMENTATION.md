# MysteryMesh — DSA Implementation Guide (Viva Reference)

This guide explains every data structure and algorithm in MysteryMesh (Milestones 2–3.5), explicitly separating **core algorithm complexity** from **diagnostic trace recording overhead**.

---

## 1. Hash Table with Double Hashing (`hash.h`, `hash.c`)

- **Purpose**: Resolves Evidence, Suspect, Link, Method, Contradiction, and LocationAction IDs in $O(1)$ average time.
- **Working Principle**:
  - Open addressing with **dynamic prime sizing**: `hash_next_prime(2 * items + 3)` guarantees a load factor $\alpha \le 0.50$ and prime capacity $M$ (so every non-zero step $h_2 \in [1, M-1]$ is coprime to $M$).
  - $h_1(k)$: polynomial rolling hash mod $M$.
  - $h_2(k) = 1 + (h_{\text{raw}}(k) \bmod (M - 1))$.
  - Probe sequence: $(h_1(k) + i \cdot h_2(k)) \bmod M$. Uses `SLOT_DELETED` tombstones.
- **Complexity**:
  - Core lookup/insert: Average **$O(1)$**, worst-case **$O(M)$**; Space **$O(M)$**.
  - Trace overhead: `HashProbeTrace` records up to `MM_HASH_TRACE_MAX` indices in **$O(1)$** per probe (**$O(1)$** fixed struct space).

---

## 2. Bounded Stack (`stack.h`, `stack.c`)

- **Purpose**: Tracks accepted evidence connections in LIFO order for Undo (`game_undo`).
- **Working Principle**: Array `items[MM_STACK_MAX_CAPACITY]` with `top = -1`, checking `STACK_ERR_OVERFLOW` and `STACK_ERR_UNDERFLOW`.
- **Complexity**:
  - Stack Push / Pop / Peek: **$O(1)$** time, **$O(C)$** space.
  - Full `game_undo()`: **$O(R \cdot S + T + V + E)$** to recompute candidate sets, re-evaluate the proof tree, and rebuild graph edges.

---

## 3. Binary Expression Tree (`expression.h`, `expression.c`)

- **Purpose**: Evaluates the case's formal proof condition (`A B AND C D OR AND`) without hardcoding logic.
- **Working Principle**: Postfix tokens are parsed via an explicit `ExprNode *` stack (`right` popped before `left` in `expr_build_from_postfix`, traced step-by-step via `expr_trace_postfix_build`), then evaluated by recursive postorder traversal (`expr_evaluate_postorder`: Left -> Right -> Root) capturing `node_path` (`R`, `RL`, ...) for UI highlighting.
- **Complexity**:
  - Build: **$O(N)$** time for $N$ tokens, **$O(T)$** tree space + **$O(N)$** parser stack.
  - Postorder evaluation & free: **$O(T)$** time, **$O(H)$** recursion stack ($H \le T$).
  - Trace overhead: Appending `ExprEvalStep` / `ExprBuildStep` is **$O(1)$** per visited node/token (**$O(T)$** total evaluator steps, capped by `MM_EXPR_TRACE_MAX`).

---

## 4. Dynamic Undirected Graph (`graph.h`, `graph.c`)

- **Purpose**: Represents the investigation network of Incident, Suspects, and discovered Evidence.
- **Working Principle**: Array `adj_lists[V]` of singly linked `GraphAdjNode` chains. Undirected edges insert both directions after checking `u != v` (self-loops) and `!graph_has_edge(g, u, v)` (duplicates). `game_rebuild_graph()` frees old chains and rebuilds from active links, preserving shared edges like `INCIDENT -- C05` while either `C` or `D` is active.
- **Complexity**:
  - Space: **$O(V + E)$** ($2E$ linked nodes).
  - Edge add/remove: **$O(\deg(u) + \deg(v))$**.
  - Full rebuild: **$O(V + E)$**.

---

## 5. Circular Array Queue (`queue.h`, `queue.c`)

- **Purpose**: FIFO queue for BFS using wraparound modulo arithmetic without element shifting.
- **Working Principle**: `front = 0`, `rear = capacity - 1`, `size = 0`. Enqueue advances `rear = (rear + 1) % capacity`; Dequeue advances `front = (front + 1) % capacity`. Handles `QUEUE_ERR_OVERFLOW` and `QUEUE_ERR_UNDERFLOW`.
- **Complexity**: Enqueue/Dequeue/Peek **$O(1)$** time; `queue_snapshot` **$O(\text{size})$** time; **$O(C)$** space.

---

## 6. Breadth First Search (`bfs.h`, `bfs.c`)

- **Purpose**: Computes shortest unweighted paths between visible vertices (e.g., `C03 -> C04 -> S02(Dev)`).
- **Working Principle**: Marks `visited` **on enqueue** using `CircularQueue`, skips hidden vertices, tracks `parent[]`, and reconstructs the shortest path backward.
- **Complexity**:
  - **Core BFS algorithm**: **$O(V + E)$** time and **$O(V)$** auxiliary space (`visited`, `parent`, `CircularQueue` sized to `queue_capacity = visible_vertex_count`).
  - **Trace recording overhead**: Capturing `queue_snapshot`, `queue_slots` (raw circular buffer indices `-1` or vertex index), `visited_snapshot`, and `parent_snapshot` of size $O(V)$ at each enqueue/dequeue step (`<= 2V` steps, capped at `MM_BFS_MAX_STEPS`) adds **$O(V)$** per step, making traced execution **$O(V^2 + E)$** time and **$O(\text{steps} \cdot V)$** trace buffer space when step-by-step animation data is recorded.

---

## 7. Recursive Depth First Search (`dfs.h`, `dfs.c`)

- **Purpose**: Explores reachable paths recursively and detects disconnected evidence groups (`C08 + C09`) and isolated evidence cards.
- **Working Principle**: Recursive traversal with `visited[]` and `parent` tracking. Skips hidden vertices and already-visited non-parent neighbours (cycle safety).
- **Complexity**:
  - **Core DFS & component scan**: **$O(V + E)$** time and **$O(V)$** space (`visited[]` + recursion stack).
  - **Trace recording overhead**: Logging `DFSEvent` entries (`VISIT`, `SKIP_CYCLE`, `BACKTRACK`) is **$O(1)$** per edge/vertex visit, remaining **$O(V + E)$** time (bounded by `MM_DFS_MAX_EVENTS`).

---

## 8. Dialogue Decision Tree (`dialogue.h`, `dialogue.c`)

- **Purpose**: Drives suspect interrogations, follow-up questions, evidence/contradiction-gated branches (`DCOND_*`), and confrontation state transitions.
- **Working Principle**: Directed graph/tree of `DialogueNode` structs indexed by string IDs, with per-suspect active root tracking (`suspect_active_root[]`) so revisiting a confronted suspect displays their updated demeanor.
- **Complexity**: Transition & unlock check **$O(1)$** per choice (or **$O(N_d)$** linear lookup on unindexed node IDs, **$O(1)$** per condition check); Space **$O(N_d)$** for $N_d$ dialogue nodes.

---

## 9. Singly Linked Hypothesis List (`hypothesis.h`, `hypothesis.c`)

- **Purpose**: Stores tentative, unverified player theories (`H01`, `H02`, ...) separately from validated deductions.
- **Working Principle**: Dynamic singly linked list (`Hypothesis *head`) supporting tail insertion and removal by ID. Strictly isolated from `deduction.c`, `graph.c`, and `verdict`.
- **Complexity**: Tail insert **$O(H)$**, removal by ID **$O(H)$**, count **$O(1)$**, space **$O(H)$** for $H$ active hypotheses.

---

## 10. Candidate Set Intersection (`deduction.h`, `deduction.c`)

- **Purpose**: Eliminates suspects consistently across active constraining proof links (`constrains_suspects == true`) without hardcoding the culprit.
- **Complexity**: **$O(R \cdot S)$** time for $R$ rules and $S$ suspects; **$O(S)$** space.

---

## 11. Milestone 5D Visualisation Separation Principle

All 9 DSA Lab & What-if views in `public/js/` strictly animate and format structured JSON traces returned by C (`/api/dsa/*`, `/api/graph/*`, `/api/whatif/*`). No shortest-path, DFS, hashing, candidate elimination, or postfix tree evaluation logic exists in JavaScript.
