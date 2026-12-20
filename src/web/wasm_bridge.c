#include "json_response.h"
#include "../core/bfs.h"
#include "../core/case_loader.h"
#include "../core/dfs.h"
#include "../core/dialogue.h"
#include "../core/game.h"
#include "../../vendor/cjson/cJSON.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#else
#define EMSCRIPTEN_KEEPALIVE
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool g_wasm_ready = false;
static Case *g_wasm_case = NULL;
static GameState g_wasm_gs;
static char *g_last_resp = NULL;

static void ensure_init(void) {
    char err[256] = {0};
    if (g_wasm_ready) {
        return;
    }
    if (!case_load_from_file("/cases/chime.json", &g_wasm_case, err, sizeof(err)) || !g_wasm_case) {
        return;
    }
    if (!game_init(&g_wasm_gs, g_wasm_case, err, sizeof(err))) {
        case_free(g_wasm_case);
        g_wasm_case = NULL;
        return;
    }
    g_wasm_ready = true;
}

static const char *wrap_resp(int status_code, char *payload_json) {
    cJSON *env;
    cJSON *parsed = NULL;
    char *out;

    if (g_last_resp) {
        free(g_last_resp);
        g_last_resp = NULL;
    }
    env = cJSON_CreateObject();
    cJSON_AddNumberToObject(env, "status", status_code);
    if (payload_json) {
        parsed = cJSON_Parse(payload_json);
        free(payload_json);
    }
    if (parsed) {
        cJSON_AddItemToObject(env, "body", parsed);
    } else {
        cJSON_AddNullToObject(env, "body");
    }
    out = cJSON_PrintUnformatted(env);
    cJSON_Delete(env);
    g_last_resp = out;
    return g_last_resp ? g_last_resp : "{\"status\":500,\"body\":{\"ok\":false}}";
}

static const char *ret_ok(cJSON *data) {
    return wrap_resp(200, json_resp_ok_string(data));
}

static const char *ret_err(int status, const char *code, const char *msg) {
    return wrap_resp(status, json_resp_error_string(code, msg));
}

static const char *get_str_field(const cJSON *obj, const char *key) {
    const cJSON *it = obj ? cJSON_GetObjectItemCaseSensitive(obj, key) : NULL;
    if (!cJSON_IsString(it) || !it->valuestring) {
        return NULL;
    }
    return it->valuestring;
}

static bool require_dsa_wasm(bool allow_whatif) {
    return game_shows_dsa_details(&g_wasm_gs) || (allow_whatif && g_wasm_gs.whatif.active);
}

EMSCRIPTEN_KEEPALIVE
const char *mm_wasm_call(const char *method, const char *raw_path, const char *body_str) {
    char path[256];
    const char *query = NULL;
    cJSON *req = NULL;

    ensure_init();
    if (!g_wasm_ready) {
        return ret_err(500, "INIT_FAILED", "Failed to initialize WebAssembly C engine.");
    }

    if (!raw_path) {
        return ret_err(400, "INVALID_PATH", "Missing path.");
    }
    {
        const char *q = strchr(raw_path, '?');
        size_t plen = q ? (size_t)(q - raw_path) : strlen(raw_path);
        if (plen >= sizeof(path)) {
            plen = sizeof(path) - 1;
        }
        memcpy(path, raw_path, plen);
        path[plen] = '\0';
        if (q) {
            query = q + 1;
        }
    }

    if (body_str && body_str[0] != '\0') {
        req = cJSON_Parse(body_str);
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/health") == 0) {
        cJSON *d = cJSON_CreateObject();
        cJSON_AddStringToObject(d, "status", "ok");
        cJSON_AddStringToObject(d, "runtime", "wasm");
        cJSON_AddStringToObject(d, "active_case_id", g_wasm_case->id);
        cJSON_AddStringToObject(d, "mode", game_shows_dsa_details(&g_wasm_gs) ? "dsa_lab" : "player");
        if (req) cJSON_Delete(req);
        return ret_ok(d);
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/cases") == 0) {
        cJSON *arr = cJSON_CreateArray();
        cJSON *item = cJSON_CreateObject();
        int playable = 0;
        for (int i = 0; i < g_wasm_case->evidence_count; ++i) {
            if (!g_wasm_case->evidence[i].is_epilogue) {
                playable++;
            }
        }
        cJSON_AddStringToObject(item, "id", g_wasm_case->id);
        cJSON_AddStringToObject(item, "title", g_wasm_case->title);
        cJSON_AddStringToObject(item, "difficulty", g_wasm_case->difficulty ? g_wasm_case->difficulty : "Standard");
        cJSON_AddStringToObject(item, "estimated_duration",
                                g_wasm_case->estimated_duration ? g_wasm_case->estimated_duration : "8-12 minutes");
        cJSON_AddStringToObject(item, "briefing", g_wasm_case->briefing);
        cJSON_AddNumberToObject(item, "suspect_count", g_wasm_case->suspect_count);
        cJSON_AddNumberToObject(item, "location_count", g_wasm_case->location_count);
        cJSON_AddNumberToObject(item, "playable_evidence_count", playable);
        cJSON_AddItemToArray(arr, item);
        if (req) cJSON_Delete(req);
        return ret_ok(arr);
    }

    if (strcmp(method, "POST") == 0 &&
        (strcmp(path, "/api/case/start") == 0 || strcmp(path, "/api/reset") == 0)) {
        game_reset(&g_wasm_gs);
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_state(&g_wasm_gs));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/state") == 0) {
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_state(&g_wasm_gs));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/mode") == 0) {
        const char *mode_str = get_str_field(req, "mode");
        if (!mode_str) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_PARAMETER", "Missing 'mode' ('player' or 'dsa_lab').");
        }
        if (strcmp(mode_str, "player") == 0) {
            game_set_mode(&g_wasm_gs, GAME_MODE_PLAYER);
        } else if (strcmp(mode_str, "dsa_lab") == 0) {
            game_set_mode(&g_wasm_gs, GAME_MODE_DSA_LAB);
        } else {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_MODE", "Mode must be 'player' or 'dsa_lab'.");
        }
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_state(&g_wasm_gs));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/locations") == 0) {
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_locations(&g_wasm_gs));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/location/action") == 0) {
        const char *action_id = get_str_field(req, "action_id");
        LocationActionResult res;
        cJSON *data;
        cJSON *unlocked_arr;
        if (!action_id) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_PARAMETER", "Missing 'action_id'.");
        }
        if (!game_perform_location_action(&g_wasm_gs, action_id, &res)) {
            int status = (g_wasm_gs.solved && !g_wasm_gs.whatif.active) ? 409 : 404;
            if (req) cJSON_Delete(req);
            return ret_err(status, "ACTION_FAILED", res.message);
        }
        data = cJSON_CreateObject();
        cJSON_AddBoolToObject(data, "success", 1);
        cJSON_AddBoolToObject(data, "newly_completed", res.newly_completed ? 1 : 0);
        cJSON_AddStringToObject(data, "message", res.message);
        unlocked_arr = cJSON_CreateArray();
        for (int i = 0; i < g_wasm_case->evidence_count; ++i) {
            if (g_wasm_case->evidence[i].requires_unlock && g_wasm_case->evidence[i].unlock_action_id &&
                strcmp(g_wasm_case->evidence[i].unlock_action_id, action_id) == 0) {
                cJSON *stub = cJSON_CreateObject();
                cJSON_AddStringToObject(stub, "id", g_wasm_case->evidence[i].id);
                cJSON_AddStringToObject(stub, "title", g_wasm_case->evidence[i].title);
                cJSON_AddItemToArray(unlocked_arr, stub);
            }
        }
        cJSON_AddItemToObject(data, "unlocked_evidence", unlocked_arr);
        if (req) cJSON_Delete(req);
        return ret_ok(data);
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/suspects") == 0) {
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_suspects(&g_wasm_gs));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/evidence/inspect") == 0) {
        const char *ev_id = get_str_field(req, "evidence_id");
        InspectResult res;
        const Evidence *ev;
        cJSON *data;
        cJSON *ev_obj;
        if (!ev_id) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_PARAMETER", "Missing 'evidence_id'.");
        }
        if (!game_inspect_evidence(&g_wasm_gs, ev_id, &res)) {
            if (req) cJSON_Delete(req);
            if (res.blocked_by_condition) {
                return ret_err(403, "EVIDENCE_LOCKED", res.message);
            } else if (strstr(res.message, "sealed") != NULL || strstr(res.message, "locked") != NULL) {
                return ret_err(403, "EPILOGUE_SEALED", res.message);
            }
            return ret_err(404, "EVIDENCE_NOT_FOUND", res.message);
        }
        ev = &g_wasm_case->evidence[res.evidence_index];
        data = cJSON_CreateObject();
        ev_obj = cJSON_CreateObject();
        cJSON_AddStringToObject(ev_obj, "id", ev->id);
        cJSON_AddStringToObject(ev_obj, "title", ev->title);
        cJSON_AddStringToObject(ev_obj, "location_id", g_wasm_case->locations[ev->location_index].id);
        cJSON_AddStringToObject(ev_obj, "location_name", g_wasm_case->locations[ev->location_index].name);
        cJSON_AddStringToObject(ev_obj, "text", ev->text);
        cJSON_AddBoolToObject(ev_obj, "newly_discovered", res.newly_discovered ? 1 : 0);
        cJSON_AddItemToObject(data, "evidence", ev_obj);
        if (game_shows_dsa_details(&g_wasm_gs)) {
            cJSON_AddItemToObject(data, "hash_trace", json_build_hash_trace(&res.hash_trace));
        }
        if (req) cJSON_Delete(req);
        return ret_ok(data);
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/evidence/collected") == 0) {
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_collected_evidence(&g_wasm_gs));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/interrogation/start") == 0) {
        const char *suspect_id = get_str_field(req, "suspect_id");
        int node_idx;
        if (!suspect_id) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_PARAMETER", "Missing 'suspect_id'.");
        }
        node_idx = game_start_interrogation(&g_wasm_gs, suspect_id);
        if (req) cJSON_Delete(req);
        if (node_idx < 0) {
            return ret_err(404, "SUSPECT_NOT_FOUND", "Unknown suspect ID or no dialogue available.");
        }
        return ret_ok(json_build_dialogue_node(&g_wasm_gs, node_idx));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/interrogation/choose") == 0) {
        const char *node_id = get_str_field(req, "node_id");
        const cJSON *choice_item = req ? cJSON_GetObjectItemCaseSensitive(req, "choice_index") : NULL;
        int cur_idx;
        DialogueStepResult step;
        if (!node_id || !choice_item || !cJSON_IsNumber(choice_item)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_PARAMETER", "Missing 'node_id' or numeric 'choice_index'.");
        }
        cur_idx = dialogue_find_node_index(g_wasm_case, node_id);
        if (cur_idx < 0) {
            if (req) cJSON_Delete(req);
            return ret_err(404, "NODE_NOT_FOUND", "Unknown dialogue node ID.");
        }
        if (!game_interrogate_choose(&g_wasm_gs, cur_idx, choice_item->valueint, &step)) {
            if (req) cJSON_Delete(req);
            if (g_wasm_gs.solved && !g_wasm_gs.whatif.active) {
                return ret_err(409, "SOLVED_STATE_LOCKED", step.message);
            } else if (step.locked) {
                return ret_err(403, "CHOICE_LOCKED", step.message);
            }
            return ret_err(400, "INVALID_CHOICE", step.message);
        }
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_dialogue_node(&g_wasm_gs, step.next_node_index));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/interrogation/present") == 0) {
        const char *suspect_id = get_str_field(req, "suspect_id");
        const char *node_id = get_str_field(req, "node_id");
        const char *ev_id = get_str_field(req, "evidence_id");
        int node_idx, kind = 0, ev_idx = -1;
        ContradictionResult cr;
        cJSON *data;
        if (!suspect_id || !node_id || !ev_id) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_PARAMETER", "Missing 'suspect_id', 'node_id', or 'evidence_id'.");
        }
        if (g_wasm_gs.solved && !g_wasm_gs.whatif.active) {
            if (req) cJSON_Delete(req);
            return ret_err(409, "SOLVED_STATE_LOCKED", "Case is already solved; solved investigation is locked.");
        }
        node_idx = dialogue_find_node_index(g_wasm_case, node_id);
        if (node_idx < 0) {
            if (req) cJSON_Delete(req);
            return ret_err(404, "NODE_NOT_FOUND", "Unknown dialogue node ID.");
        }
        if (!game_lookup_id(&g_wasm_gs, ev_id, &kind, &ev_idx, NULL) || kind != HASH_KIND_EVIDENCE) {
            if (req) cJSON_Delete(req);
            return ret_err(404, "EVIDENCE_NOT_FOUND", "Unknown evidence ID.");
        }
        if (!g_wasm_gs.evidence_discovered[ev_idx]) {
            if (req) cJSON_Delete(req);
            return ret_err(403, "EVIDENCE_NOT_DISCOVERED", "You must inspect this evidence before presenting it.");
        }
        (void)game_interrogate_present_evidence(&g_wasm_gs, suspect_id, node_idx, ev_id, &cr);
        if (req) cJSON_Delete(req);
        data = cJSON_CreateObject();
        cJSON_AddBoolToObject(data, "matched", cr.matched ? 1 : 0);
        cJSON_AddBoolToObject(data, "newly_discovered", cr.newly_discovered ? 1 : 0);
        cJSON_AddStringToObject(data, "message", cr.message);
        if (cr.matched) {
            cJSON_AddStringToObject(data, "contradiction_id", cr.contradiction_id);
            cJSON_AddStringToObject(data, "finding_text", cr.finding_text);
            if (cr.unlocked_node_index >= 0) {
                cJSON_AddItemToObject(data, "unlocked_node", json_build_dialogue_node(&g_wasm_gs, cr.unlocked_node_index));
            }
        }
        return ret_ok(data);
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/contradictions") == 0) {
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_contradictions(&g_wasm_gs));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/connection/create") == 0) {
        const char *ev_a = get_str_field(req, "evidence_a_id");
        const char *ev_b = get_str_field(req, "evidence_b_id");
        const char *rel = get_str_field(req, "relation");
        ConnectResult res;
        cJSON *data;
        if (!ev_a || !ev_b || !rel) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_PARAMETER", "Missing 'evidence_a_id', 'evidence_b_id', or 'relation'.");
        }
        if (g_wasm_gs.solved && !g_wasm_gs.whatif.active) {
            if (req) cJSON_Delete(req);
            return ret_err(409, "SOLVED_STATE_LOCKED", "Case is already solved. Enter What-if Analysis to modify connections.");
        }
        if (!game_connect_evidence(&g_wasm_gs, ev_a, ev_b, rel, &res)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "CONNECTION_REJECTED", res.message);
        }
        if (req) cJSON_Delete(req);
        data = cJSON_CreateObject();
        cJSON_AddBoolToObject(data, "accepted", 1);
        cJSON_AddStringToObject(data, "link_id", res.link_id);
        cJSON_AddStringToObject(data, "consequence", res.consequence);
        cJSON_AddStringToObject(data, "message", res.message);
        if (game_shows_dsa_details(&g_wasm_gs) || g_wasm_gs.whatif.active) {
            cJSON_AddNumberToObject(data, "candidate_count", res.updated_candidates.count);
            cJSON_AddBoolToObject(data, "proof_satisfied", res.proof_currently_satisfied ? 1 : 0);
            cJSON_AddItemToObject(data, "hash_trace_a", json_build_hash_trace(&res.hash_trace_a));
            cJSON_AddItemToObject(data, "hash_trace_b", json_build_hash_trace(&res.hash_trace_b));
        }
        return ret_ok(data);
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/connections") == 0) {
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_connections(&g_wasm_gs));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/undo") == 0) {
        UndoResult res;
        cJSON *data;
        if (req) cJSON_Delete(req);
        if (g_wasm_gs.solved && !g_wasm_gs.whatif.active) {
            return ret_err(409, "SOLVED_STATE_LOCKED", "Case is already solved. Enter What-if Analysis to modify connections.");
        }
        if (!game_undo(&g_wasm_gs, &res)) {
            return ret_err(400, "UNDO_FAILED", res.message);
        }
        data = cJSON_CreateObject();
        cJSON_AddBoolToObject(data, "undone", 1);
        cJSON_AddStringToObject(data, "link_id", res.popped.link_id);
        cJSON_AddStringToObject(data, "message", res.message);
        cJSON_AddNumberToObject(data, "stack_size", stack_size(&g_wasm_gs.history_stack));
        if (game_shows_dsa_details(&g_wasm_gs) || g_wasm_gs.whatif.active) {
            cJSON_AddNumberToObject(data, "candidate_count", res.updated_candidates.count);
            cJSON_AddBoolToObject(data, "proof_satisfied", res.proof_currently_satisfied ? 1 : 0);
        }
        return ret_ok(data);
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/hypothesis/create") == 0) {
        const char *eid = get_str_field(req, "evidence_id");
        const char *sid = get_str_field(req, "suspect_id");
        const char *note = get_str_field(req, "note");
        Hypothesis created;
        char err[256] = {0};
        cJSON *data;
        if (!eid || !sid) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_PARAMETER", "Missing 'evidence_id' or 'suspect_id'.");
        }
        if (g_wasm_gs.solved || g_wasm_gs.whatif.active) {
            if (req) cJSON_Delete(req);
            return ret_err(409, "HYPOTHESIS_LOCKED", "Hypotheses cannot be modified after solving or during What-if Analysis.");
        }
        if (!game_create_hypothesis(&g_wasm_gs, eid, sid, note, &created, err, sizeof(err))) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "HYPOTHESIS_REJECTED", err);
        }
        if (req) cJSON_Delete(req);
        data = cJSON_CreateObject();
        cJSON_AddNumberToObject(data, "id", created.id);
        cJSON_AddStringToObject(data, "evidence_id", created.evidence_id);
        cJSON_AddStringToObject(data, "suspect_id", created.suspect_id);
        cJSON_AddStringToObject(data, "note", created.note);
        cJSON_AddBoolToObject(data, "verified", 0);
        return ret_ok(data);
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/hypothesis/remove") == 0) {
        const cJSON *id_item = req ? cJSON_GetObjectItemCaseSensitive(req, "hypothesis_id") : NULL;
        char err[256] = {0};
        cJSON *data;
        if (!id_item || !cJSON_IsNumber(id_item)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_PARAMETER", "Missing numeric 'hypothesis_id'.");
        }
        if (g_wasm_gs.solved || g_wasm_gs.whatif.active) {
            if (req) cJSON_Delete(req);
            return ret_err(409, "HYPOTHESIS_LOCKED", "Hypotheses cannot be modified after solving or during What-if Analysis.");
        }
        if (!game_remove_hypothesis(&g_wasm_gs, id_item->valueint, err, sizeof(err))) {
            if (req) cJSON_Delete(req);
            return ret_err(404, "HYPOTHESIS_NOT_FOUND", err);
        }
        if (req) cJSON_Delete(req);
        data = cJSON_CreateObject();
        cJSON_AddBoolToObject(data, "removed", 1);
        return ret_ok(data);
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/hypotheses") == 0) {
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_hypotheses(&g_wasm_gs));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/graph") == 0) {
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_graph(&g_wasm_gs, require_dsa_wasm(true)));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/graph/bfs") == 0) {
        const char *src = get_str_field(req, "source_id");
        const char *dst = get_str_field(req, "destination_id");
        BFSResult res;
        BFSStatus st;
        if (!require_dsa_wasm(true)) {
            if (req) cJSON_Delete(req);
            return ret_err(403, "FORBIDDEN_IN_PLAYER_MODE", "This endpoint is only available in DSA Lab Mode.");
        }
        if (!src || !dst) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_PARAMETER", "Missing 'source_id' or 'destination_id'.");
        }
        st = game_find_shortest_path(&g_wasm_gs, src, dst, &res);
        if (req) cJSON_Delete(req);
        if (st == BFS_ERR_HIDDEN_VERTEX) {
            return ret_err(403, "HIDDEN_VERTEX", "Source and destination vertices must be visible on the board.");
        }
        if (st == BFS_ERR_INVALID_VERTEX) {
            return ret_err(404, "VERTEX_NOT_FOUND", "Unknown source or destination vertex ID.");
        }
        return ret_ok(json_build_bfs_result(&g_wasm_gs, &res));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/graph/dfs") == 0) {
        const char *sid = get_str_field(req, "start_id");
        DFSTrace tr;
        DFSStatus st;
        if (!require_dsa_wasm(true)) {
            if (req) cJSON_Delete(req);
            return ret_err(403, "FORBIDDEN_IN_PLAYER_MODE", "This endpoint is only available in DSA Lab Mode.");
        }
        if (!sid) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_PARAMETER", "Missing 'start_id'.");
        }
        st = game_dfs_from(&g_wasm_gs, sid, &tr);
        if (req) cJSON_Delete(req);
        if (st == DFS_ERR_HIDDEN_VERTEX) {
            return ret_err(403, "HIDDEN_VERTEX", "Start vertex must be visible on the board.");
        }
        if (st == DFS_ERR_INVALID_VERTEX) {
            return ret_err(404, "VERTEX_NOT_FOUND", "Unknown start vertex ID.");
        }
        return ret_ok(json_build_dfs_trace(&g_wasm_gs, &tr));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/graph/components") == 0) {
        DFSComponentsResult res;
        if (req) cJSON_Delete(req);
        if (!require_dsa_wasm(true)) {
            return ret_err(403, "FORBIDDEN_IN_PLAYER_MODE", "This endpoint is only available in DSA Lab Mode.");
        }
        if (!game_find_components(&g_wasm_gs, &res)) {
            return ret_err(500, "DFS_FAILED", "Failed to compute components.");
        }
        return ret_ok(json_build_dfs_components(&g_wasm_gs, &res));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/dsa/hash") == 0) {
        HashProbeTrace probe;
        bool has_probe = false;
        if (req) cJSON_Delete(req);
        if (!require_dsa_wasm(false)) {
            return ret_err(403, "FORBIDDEN_IN_PLAYER_MODE", "This endpoint is only available in DSA Lab Mode.");
        }
        if (query && strncmp(query, "key=", 4) == 0 && query[4] != '\0') {
            int k = 0, idx = -1;
            (void)game_lookup_id(&g_wasm_gs, query + 4, &k, &idx, &probe);
            has_probe = true;
        }
        return ret_ok(json_build_hash_table(&g_wasm_gs, has_probe ? &probe : NULL));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/dsa/stack") == 0) {
        if (req) cJSON_Delete(req);
        if (!require_dsa_wasm(false)) return ret_err(403, "FORBIDDEN_IN_PLAYER_MODE", "DSA Lab Mode required.");
        return ret_ok(json_build_stack(&g_wasm_gs));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/dsa/expression-tree") == 0) {
        if (req) cJSON_Delete(req);
        if (!require_dsa_wasm(false)) return ret_err(403, "FORBIDDEN_IN_PLAYER_MODE", "DSA Lab Mode required.");
        return ret_ok(json_build_expression_tree(&g_wasm_gs));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/dsa/candidates") == 0) {
        if (req) cJSON_Delete(req);
        if (!require_dsa_wasm(false)) return ret_err(403, "FORBIDDEN_IN_PLAYER_MODE", "DSA Lab Mode required.");
        return ret_ok(json_build_candidates(&g_wasm_gs));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/dsa/adjacency") == 0) {
        if (req) cJSON_Delete(req);
        if (!require_dsa_wasm(false)) return ret_err(403, "FORBIDDEN_IN_PLAYER_MODE", "DSA Lab Mode required.");
        return ret_ok(json_build_adjacency(&g_wasm_gs));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/hint") == 0) {
        char buf[320] = {0};
        cJSON *d = cJSON_CreateObject();
        if (req) cJSON_Delete(req);
        (void)game_request_hint(&g_wasm_gs, buf, sizeof(buf));
        cJSON_AddStringToObject(d, "hint", buf);
        cJSON_AddNumberToObject(d, "hints_used", g_wasm_gs.stats.hints_used);
        return ret_ok(d);
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/accuse") == 0) {
        const char *suspect_id = get_str_field(req, "suspect_id");
        const char *method_id = get_str_field(req, "method_id");
        const cJSON *cited_arr = req ? cJSON_GetObjectItemCaseSensitive(req, "cited_link_ids") : NULL;
        const char *cited_ids[MM_MAX_LINKS];
        int cited_count = 0;
        VerdictResult vr;
        cJSON *data;
        if (!suspect_id || !method_id || !cited_arr || !cJSON_IsArray(cited_arr)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_PARAMETER", "Missing 'suspect_id', 'method_id', or 'cited_link_ids' array.");
        }
        cited_count = cJSON_GetArraySize(cited_arr);
        if (cited_count > MM_MAX_LINKS) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "TOO_MANY_LINKS", "Too many cited links.");
        }
        for (int i = 0; i < cited_count; ++i) {
            const cJSON *it = cJSON_GetArrayItem(cited_arr, i);
            if (!cJSON_IsString(it) || !it->valuestring) {
                if (req) cJSON_Delete(req);
                return ret_err(400, "INVALID_PARAMETER", "cited_link_ids must contain strings.");
            }
            cited_ids[i] = it->valuestring;
        }
        game_accuse(&g_wasm_gs, suspect_id, method_id, cited_ids, cited_count, &vr);
        if (req) cJSON_Delete(req);
        if (vr.status == VERDICT_ERR_INVALID_INPUT) {
            return ret_err(400, "INVALID_ACCUSATION", vr.message);
        }
        if (vr.status == VERDICT_ERR_UNVALIDATED_LINK) {
            return ret_err(403, "UNVALIDATED_LINK", vr.message);
        }
        data = cJSON_CreateObject();
        cJSON_AddStringToObject(data, "status", verdict_status_string(vr.status));
        cJSON_AddBoolToObject(data, "solved", (vr.status == VERDICT_SOLVED) ? 1 : 0);
        cJSON_AddStringToObject(data, "message", vr.message);
        if (game_shows_dsa_details(&g_wasm_gs)) {
            cJSON_AddNumberToObject(data, "remaining_candidate_count", vr.remaining_candidates.count);
        }
        if (vr.status == VERDICT_SOLVED) {
            if (vr.epilogue_evidence_index >= 0) {
                const Evidence *ep = &g_wasm_case->evidence[vr.epilogue_evidence_index];
                cJSON *ep_obj = cJSON_CreateObject();
                cJSON_AddStringToObject(ep_obj, "id", ep->id);
                cJSON_AddStringToObject(ep_obj, "title", ep->title);
                cJSON_AddStringToObject(ep_obj, "text", ep->text);
                cJSON_AddItemToObject(data, "epilogue", ep_obj);
            }
            if (vr.walkthrough) {
                cJSON_AddStringToObject(data, "walkthrough", vr.walkthrough);
            }
            cJSON_AddItemToObject(data, "statistics", json_build_statistics(&g_wasm_gs));
        }
        return ret_ok(data);
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/resolution") == 0) {
        if (req) cJSON_Delete(req);
        if (!g_wasm_gs.solved) {
            return ret_err(409, "CASE_NOT_SOLVED", "Resolution details remain sealed until the case is solved.");
        }
        return ret_ok(json_build_resolution(&g_wasm_gs));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/statistics") == 0) {
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_statistics(&g_wasm_gs));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/whatif") == 0) {
        if (req) cJSON_Delete(req);
        if (!g_wasm_gs.whatif.active) {
            return ret_err(409, "WHATIF_NOT_ACTIVE", "What-if Analysis Mode is not currently active.");
        }
        return ret_ok(json_build_whatif_state(&g_wasm_gs, "Resumed active What-if Analysis sandbox."));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/whatif/enter") == 0) {
        char msg[256] = {0};
        if (req) cJSON_Delete(req);
        if (!game_enter_whatif(&g_wasm_gs, msg, sizeof(msg))) {
            return ret_err(409, "WHATIF_UNAVAILABLE", msg);
        }
        return ret_ok(json_build_whatif_state(&g_wasm_gs, msg));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/whatif/remove") == 0) {
        const char *lid = get_str_field(req, "link_id");
        WhatIfLinkResult res;
        if (!lid) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_PARAMETER", "Missing 'link_id'.");
        }
        if (!g_wasm_gs.whatif.active) {
            if (req) cJSON_Delete(req);
            return ret_err(409, "WHATIF_NOT_ACTIVE", "What-if Analysis Mode is not active.");
        }
        if (!game_whatif_remove_link(&g_wasm_gs, lid, &res)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "WHATIF_REMOVE_FAILED", res.message);
        }
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_whatif_state(&g_wasm_gs, res.message));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/whatif/restore") == 0) {
        const char *lid = get_str_field(req, "link_id");
        WhatIfLinkResult res;
        if (!lid) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_PARAMETER", "Missing 'link_id'.");
        }
        if (!g_wasm_gs.whatif.active) {
            if (req) cJSON_Delete(req);
            return ret_err(409, "WHATIF_NOT_ACTIVE", "What-if Analysis Mode is not active.");
        }
        if (!game_whatif_restore_link(&g_wasm_gs, lid, &res)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "WHATIF_RESTORE_FAILED", res.message);
        }
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_whatif_state(&g_wasm_gs, res.message));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/whatif/exit") == 0) {
        char msg[256] = {0};
        if (req) cJSON_Delete(req);
        if (!game_exit_whatif(&g_wasm_gs, msg, sizeof(msg))) {
            return ret_err(409, "WHATIF_NOT_ACTIVE", msg);
        }
        return ret_ok(json_build_whatif_state(&g_wasm_gs, msg));
    }

    if (req) cJSON_Delete(req);
    return ret_err(404, "ENDPOINT_NOT_FOUND", "Unknown API endpoint.");
}
