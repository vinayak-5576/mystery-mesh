#ifndef MYSTERYMESH_JSON_RESPONSE_H
#define MYSTERYMESH_JSON_RESPONSE_H

#include "../core/bfs.h"
#include "../core/dfs.h"
#include "../core/dialogue.h"
#include "../core/expression.h"
#include "../core/game.h"
#include "../core/hash.h"
#include "../../vendor/cjson/cJSON.h"

#include <stdbool.h>

/* Build standard {"ok": true, "data": ...} or {"ok": false, "error": {...}} JSON string. */
char *json_resp_ok_string(cJSON *data);
char *json_resp_error_string(const char *code, const char *message);

cJSON *json_build_state(const GameState *gs);
cJSON *json_build_locations(const GameState *gs);
cJSON *json_build_suspects(const GameState *gs);
cJSON *json_build_collected_evidence(const GameState *gs);
cJSON *json_build_dialogue_node(const GameState *gs, int node_idx);
cJSON *json_build_contradictions(const GameState *gs);
cJSON *json_build_connections(const GameState *gs);
cJSON *json_build_hypotheses(const GameState *gs);
cJSON *json_build_graph(const GameState *gs, bool include_indices);
cJSON *json_build_bfs_result(const GameState *gs, const BFSResult *res);
cJSON *json_build_dfs_trace(const GameState *gs, const DFSTrace *tr);
cJSON *json_build_dfs_components(const GameState *gs, const DFSComponentsResult *res);
cJSON *json_build_hash_trace(const HashProbeTrace *t);
cJSON *json_build_hash_table(const GameState *gs, const HashProbeTrace *optional_probe);
cJSON *json_build_stack(const GameState *gs);
cJSON *json_build_expression_tree(GameState *gs);
cJSON *json_build_candidates(const GameState *gs);
cJSON *json_build_adjacency(const GameState *gs);
cJSON *json_build_statistics(const GameState *gs);
cJSON *json_build_resolution(const GameState *gs);
cJSON *json_build_whatif_state(GameState *gs, const char *message);

#endif /* MYSTERYMESH_JSON_RESPONSE_H */
