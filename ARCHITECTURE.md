# MysteryMesh — Architecture (Milestone 4)

## Layered Architecture

```text
  Console Client (src/cli/main.c)        HTTP Server (src/web/server.c, routes.c, json_response.c)
                 \                                           /
                  +------->   Core C Engine (src/core/)  <--+
                                    |
                          cases/*.json (via case_loader.c + cJSON)
```

1. **Core Engine (`src/core/`)**: Pure C11/C17 data structures, algorithms, dialogue trees, contradictions, hypotheses, statistics, and `GameState`. Contains zero terminal I/O or HTTP coupling.
2. **Data-Driven Case Loading (`case_loader.h/.c`, `cases/chime.json`)**: Parses JSON via `cJSON`, validates types/bounds/references/proof leaves before populating fixed arrays, and manages dynamically allocated strings via `CaseStringPool` (`case_free()`). Static `case_chime.c` is kept temporarily for equivalence testing.
3. **Local HTTP Backend (`src/web/`)**:
   - **`server.h/.c`**: Scans `cases/` for valid case metadata, binds CivetWeb exclusively to `127.0.0.1:8080`, and serializes mutable `GameState` access with a Win32 `CRITICAL_SECTION` (`pthread_mutex_t` on POSIX).
   - **`routes.h/.c`**: Validates HTTP methods, JSON payloads, and parameters; enforces Player Mode vs. DSA Lab Mode boundaries and solved-state locks; prevents exposure of `cases/*.json`, unseen card text, correct methods, or epilogue before unlocking.
   - **`json_response.h/.c`**: Serializes `GameState`, graph nodes/edges, BFS/DFS/Hash/Stack/Expression traces, statistics, and standard `{ok, data/error}` envelopes.

---

## Memory Ownership

| Resource | Owner | Allocated In | Freed In |
|---|---|---|---|
| `Case` (JSON-loaded) + `CaseStringPool` | `WebServerContext` / caller | `case_load_from_*()` | `case_free()` |
| `HashTable.slots` | `GameState` | `game_init()` | `game_free()` |
| `ExprNode *proof_tree` | `GameState` | `game_init()` | `game_free()` |
| `GraphAdjNode` lists | `GameState.graph` | `game_rebuild_graph()` | `graph_clear_edges()` / `game_free()` |
| `Hypothesis` linked nodes | `GameState.hypotheses` | `hypothesis_add()` | `hypothesis_board_free()` |
| `SolvedSnapshot` | `GameState.whatif` | Inline value copy | No heap allocation |
| CivetWeb `mg_context` | `WebServerContext` | `web_server_start()` | `web_server_stop()` |
