#include "json_response.h"
#include "../core/bfs.h"
#include "../core/case_loader.h"
#include "../core/dfs.h"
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
        if (req) cJSON_Delete(req);
        return ret_ok(d);
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/cases") == 0) {
        cJSON *arr = cJSON_CreateArray();
        cJSON *item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "id", g_wasm_case->id);
        cJSON_AddStringToObject(item, "title", g_wasm_case->title);
        cJSON_AddStringToObject(item, "description", g_wasm_case->briefing);
        cJSON_AddStringToObject(item, "difficulty", "Standard");
        cJSON_AddStringToObject(item, "estimated_duration", "8-12 mins");
        cJSON_AddNumberToObject(item, "evidence_total", g_wasm_case->evidence_count - 1);
        cJSON_AddNumberToObject(item, "suspects_total", g_wasm_case->suspect_count);
        cJSON_AddBoolToObject(item, "active", true);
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
        const cJSON *m = req ? cJSON_GetObjectItemCaseSensitive(req, "mode") : NULL;
        if (!cJSON_IsString(m)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_MODE", "Missing mode string.");
        }
        if (strcmp(m->valuestring, "player") == 0) {
            game_set_mode(&g_wasm_gs, GAME_MODE_PLAYER);
        } else if (strcmp(m->valuestring, "dsa_lab") == 0) {
            game_set_mode(&g_wasm_gs, GAME_MODE_DSA_LAB);
        } else {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_MODE", "Mode must be player or dsa_lab.");
        }
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_state(&g_wasm_gs));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/locations") == 0) {
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_locations(&g_wasm_gs));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/location/action") == 0) {
        const cJSON *aid = req ? cJSON_GetObjectItemCaseSensitive(req, "action_id") : NULL;
        LocationActionResult res;
        if (!cJSON_IsString(aid)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_ACTION", "Missing action_id.");
        }
        if (!game_perform_location_action(&g_wasm_gs, aid->valuestring, &res)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "ACTION_FAILED", res.message);
        }
        {
            cJSON *d = cJSON_CreateObject();
            cJSON_AddBoolToObject(d, "success", res.success);
            cJSON_AddBoolToObject(d, "newly_completed", res.newly_completed);
            cJSON_AddStringToObject(d, "message", res.message);
            cJSON_AddItemToObject(d, "state", json_build_state(&g_wasm_gs));
            if (req) cJSON_Delete(req);
            return ret_ok(d);
        }
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/suspects") == 0) {
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_suspects(&g_wasm_gs));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/evidence/inspect") == 0) {
        const cJSON *eid = req ? cJSON_GetObjectItemCaseSensitive(req, "evidence_id") : NULL;
        InspectResult res;
        if (!cJSON_IsString(eid)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_EVIDENCE", "Missing evidence_id.");
        }
        if (!game_inspect_evidence(&g_wasm_gs, eid->valuestring, &res)) {
            if (req) cJSON_Delete(req);
            return ret_err(res.blocked_by_condition ? 403 : 404,
                           res.blocked_by_condition ? "EVIDENCE_LOCKED" : "NOT_FOUND",
                           res.message);
        }
        {
            cJSON *d = cJSON_CreateObject();
            const Evidence *ev = &g_wasm_case->evidence[res.evidence_index];
            const char *loc_id = (ev->location_index >= 0 && ev->location_index < g_wasm_case->location_count)
                                 ? g_wasm_case->locations[ev->location_index].id : "";
            cJSON_AddStringToObject(d, "id", ev->id);
            cJSON_AddStringToObject(d, "title", ev->title);
            cJSON_AddStringToObject(d, "text", ev->text);
            cJSON_AddStringToObject(d, "location_id", loc_id);
            cJSON_AddBoolToObject(d, "newly_discovered", res.newly_discovered);
            cJSON_AddStringToObject(d, "message", res.message);
            if (req) cJSON_Delete(req);
            return ret_ok(d);
        }
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/evidence/collected") == 0) {
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_collected_evidence(&g_wasm_gs));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/interrogation/start") == 0) {
        const cJSON *sid = req ? cJSON_GetObjectItemCaseSensitive(req, "suspect_id") : NULL;
        int nidx;
        if (!cJSON_IsString(sid)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_SUSPECT", "Missing suspect_id.");
        }
        nidx = game_start_interrogation(&g_wasm_gs, sid->valuestring);
        if (req) cJSON_Delete(req);
        if (nidx < 0) return ret_err(404, "NOT_FOUND", "Suspect not found.");
        return ret_ok(json_build_dialogue_node(&g_wasm_gs, nidx));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/interrogation/choose") == 0) {
        const cJSON *nid = req ? cJSON_GetObjectItemCaseSensitive(req, "node_id") : NULL;
        const cJSON *cidx = req ? cJSON_GetObjectItemCaseSensitive(req, "choice_index") : NULL;
        int cur_idx = -1;
        DialogueStepResult res;
        if (!cJSON_IsString(nid) || !cJSON_IsNumber(cidx)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_CHOICE", "Missing node_id or choice_index.");
        }
        for (int i = 0; i < g_wasm_case->dialogue_node_count; ++i) {
            if (strcmp(g_wasm_case->dialogue_nodes[i].id, nid->valuestring) == 0) {
                cur_idx = i;
                break;
            }
        }
        if (cur_idx < 0) {
            if (req) cJSON_Delete(req);
            return ret_err(404, "NOT_FOUND", "Dialogue node not found.");
        }
        if (!game_interrogate_choose(&g_wasm_gs, cur_idx, cidx->valueint, &res)) {
            if (req) cJSON_Delete(req);
            return ret_err(403, "CHOICE_BLOCKED", res.message);
        }
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_dialogue_node(&g_wasm_gs, res.next_node_index));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/interrogation/present") == 0) {
        const cJSON *sid = req ? cJSON_GetObjectItemCaseSensitive(req, "suspect_id") : NULL;
        const cJSON *nid = req ? cJSON_GetObjectItemCaseSensitive(req, "node_id") : NULL;
        const cJSON *eid = req ? cJSON_GetObjectItemCaseSensitive(req, "evidence_id") : NULL;
        int cur_idx = -1;
        ContradictionResult res;
        if (!cJSON_IsString(sid) || !cJSON_IsString(nid) || !cJSON_IsString(eid)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_REQUEST", "Missing suspect_id, node_id, or evidence_id.");
        }
        for (int i = 0; i < g_wasm_case->dialogue_node_count; ++i) {
            if (strcmp(g_wasm_case->dialogue_nodes[i].id, nid->valuestring) == 0) {
                cur_idx = i;
                break;
            }
        }
        if (cur_idx < 0) {
            if (req) cJSON_Delete(req);
            return ret_err(404, "NOT_FOUND", "Dialogue node not found.");
        }
        game_interrogate_present_evidence(&g_wasm_gs, sid->valuestring, cur_idx, eid->valuestring, &res);
        {
            cJSON *d = cJSON_CreateObject();
            cJSON_AddBoolToObject(d, "matched", res.matched);
            cJSON_AddStringToObject(d, "message", res.message);
            if (res.matched && res.contradiction_index >= 0) {
                cJSON_AddStringToObject(d, "contradiction_id", g_wasm_case->contradictions[res.contradiction_index].id);
                cJSON_AddStringToObject(d, "finding_text", res.finding_text);
            }
            if (res.unlocked_node_index >= 0) {
                cJSON_AddItemToObject(d, "unlocked_node", json_build_dialogue_node(&g_wasm_gs, res.unlocked_node_index));
            }
            if (req) cJSON_Delete(req);
            return ret_ok(d);
        }
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/contradictions") == 0) {
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_contradictions(&g_wasm_gs));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/connection/create") == 0) {
        const cJSON *ea = req ? cJSON_GetObjectItemCaseSensitive(req, "evidence_a_id") : NULL;
        const cJSON *eb = req ? cJSON_GetObjectItemCaseSensitive(req, "evidence_b_id") : NULL;
        const cJSON *rel = req ? cJSON_GetObjectItemCaseSensitive(req, "relation") : NULL;
        ConnectResult res;
        if (!cJSON_IsString(ea) || !cJSON_IsString(eb) || !cJSON_IsString(rel)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_CONNECTION", "Missing evidence_a_id, evidence_b_id, or relation.");
        }
        if (g_wasm_gs.solved) {
            if (req) cJSON_Delete(req);
            return ret_err(409, "CASE_SOLVED", "Solved investigation cannot be modified.");
        }
        if (!game_connect_evidence(&g_wasm_gs, ea->valuestring, eb->valuestring, rel->valuestring, &res)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "CONNECTION_REJECTED", res.message);
        }
        {
            cJSON *d = cJSON_CreateObject();
            cJSON_AddBoolToObject(d, "accepted", res.accepted);
            cJSON_AddStringToObject(d, "link_id", res.link_id ? res.link_id : "");
            cJSON_AddStringToObject(d, "consequence", res.consequence ? res.consequence : "");
            cJSON_AddStringToObject(d, "message", res.message);
            if (req) cJSON_Delete(req);
            return ret_ok(d);
        }
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/connections") == 0) {
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_connections(&g_wasm_gs));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/undo") == 0) {
        UndoResult res;
        if (req) cJSON_Delete(req);
        if (!game_undo(&g_wasm_gs, &res)) {
            return ret_err(400, "UNDO_FAILED", res.message);
        }
        return ret_ok(json_build_state(&g_wasm_gs));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/hypothesis/create") == 0) {
        const cJSON *eid = req ? cJSON_GetObjectItemCaseSensitive(req, "evidence_id") : NULL;
        const cJSON *sid = req ? cJSON_GetObjectItemCaseSensitive(req, "suspect_id") : NULL;
        const cJSON *note = req ? cJSON_GetObjectItemCaseSensitive(req, "note") : NULL;
        Hypothesis copy;
        char err[256] = {0};
        if (!cJSON_IsString(eid) || !cJSON_IsString(sid)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_HYPOTHESIS", "Missing evidence_id or suspect_id.");
        }
        if (!game_create_hypothesis(&g_wasm_gs, eid->valuestring, sid->valuestring,
                                    cJSON_IsString(note) ? note->valuestring : "",
                                    &copy, err, sizeof(err))) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "HYPOTHESIS_FAILED", err);
        }
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_hypotheses(&g_wasm_gs));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/hypothesis/remove") == 0) {
        const cJSON *hid = req ? cJSON_GetObjectItemCaseSensitive(req, "hypothesis_id") : NULL;
        char err[256] = {0};
        if (!cJSON_IsNumber(hid)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_HYPOTHESIS", "Missing hypothesis_id.");
        }
        if (!game_remove_hypothesis(&g_wasm_gs, hid->valueint, err, sizeof(err))) {
            if (req) cJSON_Delete(req);
            return ret_err(404, "NOT_FOUND", err);
        }
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_hypotheses(&g_wasm_gs));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/hypotheses") == 0) {
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_hypotheses(&g_wasm_gs));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/graph") == 0) {
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_graph(&g_wasm_gs, game_shows_dsa_details(&g_wasm_gs)));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/graph/bfs") == 0) {
        const cJSON *src = req ? cJSON_GetObjectItemCaseSensitive(req, "source_id") : NULL;
        const cJSON *dst = req ? cJSON_GetObjectItemCaseSensitive(req, "destination_id") : NULL;
        BFSResult res;
        BFSStatus st;
        if (!game_shows_dsa_details(&g_wasm_gs)) {
            if (req) cJSON_Delete(req);
            return ret_err(403, "DSA_LAB_REQUIRED", "Enable DSA Lab Mode to run BFS.");
        }
        if (!cJSON_IsString(src) || !cJSON_IsString(dst)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_BFS", "Missing source_id or destination_id.");
        }
        st = game_find_shortest_path(&g_wasm_gs, src->valuestring, dst->valuestring, &res);
        if (req) cJSON_Delete(req);
        if (st == BFS_ERR_INVALID_VERTEX || st == BFS_ERR_HIDDEN_VERTEX) {
            return ret_err(400, "BFS_VERTEX_ERROR", bfs_status_string(st));
        }
        return ret_ok(json_build_bfs_result(&g_wasm_gs, &res));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/graph/dfs") == 0) {
        const cJSON *sid = req ? cJSON_GetObjectItemCaseSensitive(req, "start_id") : NULL;
        DFSTrace tr;
        DFSStatus st;
        if (!game_shows_dsa_details(&g_wasm_gs)) {
            if (req) cJSON_Delete(req);
            return ret_err(403, "DSA_LAB_REQUIRED", "Enable DSA Lab Mode to run DFS.");
        }
        if (!cJSON_IsString(sid)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_DFS", "Missing start_id.");
        }
        st = game_dfs_from(&g_wasm_gs, sid->valuestring, &tr);
        if (req) cJSON_Delete(req);
        if (st != DFS_OK) {
            return ret_err(400, "DFS_ERROR", "Invalid or hidden start vertex.");
        }
        return ret_ok(json_build_dfs_trace(&g_wasm_gs, &tr));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/graph/components") == 0) {
        DFSComponentsResult res;
        if (req) cJSON_Delete(req);
        if (!game_shows_dsa_details(&g_wasm_gs)) {
            return ret_err(403, "DSA_LAB_REQUIRED", "Enable DSA Lab Mode to inspect components.");
        }
        game_find_components(&g_wasm_gs, &res);
        return ret_ok(json_build_dfs_components(&g_wasm_gs, &res));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/dsa/hash") == 0) {
        HashProbeTrace probe;
        bool has_probe = false;
        if (req) cJSON_Delete(req);
        if (!game_shows_dsa_details(&g_wasm_gs)) {
            return ret_err(403, "DSA_LAB_REQUIRED", "Enable DSA Lab Mode to inspect hash table.");
        }
        if (query && strncmp(query, "key=", 4) == 0 && query[4] != '\0') {
            int k = 0, idx = 0;
            game_lookup_id(&g_wasm_gs, query + 4, &k, &idx, &probe);
            has_probe = true;
        }
        return ret_ok(json_build_hash_table(&g_wasm_gs, has_probe ? &probe : NULL));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/dsa/stack") == 0) {
        if (req) cJSON_Delete(req);
        if (!game_shows_dsa_details(&g_wasm_gs)) return ret_err(403, "DSA_LAB_REQUIRED", "DSA Lab required.");
        return ret_ok(json_build_stack(&g_wasm_gs));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/dsa/expression-tree") == 0) {
        if (req) cJSON_Delete(req);
        if (!game_shows_dsa_details(&g_wasm_gs)) return ret_err(403, "DSA_LAB_REQUIRED", "DSA Lab required.");
        return ret_ok(json_build_expression_tree(&g_wasm_gs));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/dsa/candidates") == 0) {
        if (req) cJSON_Delete(req);
        if (!game_shows_dsa_details(&g_wasm_gs)) return ret_err(403, "DSA_LAB_REQUIRED", "DSA Lab required.");
        return ret_ok(json_build_candidates(&g_wasm_gs));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/dsa/adjacency") == 0) {
        if (req) cJSON_Delete(req);
        if (!game_shows_dsa_details(&g_wasm_gs)) return ret_err(403, "DSA_LAB_REQUIRED", "DSA Lab required.");
        return ret_ok(json_build_adjacency(&g_wasm_gs));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/hint") == 0) {
        char buf[512] = {0};
        cJSON *d;
        if (req) cJSON_Delete(req);
        game_request_hint(&g_wasm_gs, buf, sizeof(buf));
        d = cJSON_CreateObject();
        cJSON_AddStringToObject(d, "hint", buf);
        cJSON_AddNumberToObject(d, "hints_used", g_wasm_gs.stats.hints_used);
        return ret_ok(d);
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/accuse") == 0) {
        const cJSON *sid = req ? cJSON_GetObjectItemCaseSensitive(req, "suspect_id") : NULL;
        const cJSON *mid = req ? cJSON_GetObjectItemCaseSensitive(req, "method_id") : NULL;
        const cJSON *links = req ? cJSON_GetObjectItemCaseSensitive(req, "cited_link_ids") : NULL;
        const char *cited[MM_MAX_LINKS];
        int count = 0;
        VerdictResult res;
        if (!cJSON_IsString(sid) || !cJSON_IsString(mid) || !cJSON_IsArray(links)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_ACCUSATION", "Missing suspect_id, method_id, or cited_link_ids.");
        }
        cJSON *el;
        cJSON_ArrayForEach(el, links) {
            if (cJSON_IsString(el) && count < MM_MAX_LINKS) {
                cited[count++] = el->valuestring;
            }
        }
        game_accuse(&g_wasm_gs, sid->valuestring, mid->valuestring, cited, count, &res);
        if (req) cJSON_Delete(req);
        if (res.status == VERDICT_ERR_UNVALIDATED_LINK) {
            return ret_err(403, "UNVALIDATED_LINK", res.message);
        }
        if (res.status == VERDICT_SOLVED) {
            return ret_ok(json_build_resolution(&g_wasm_gs));
        }
        {
            cJSON *d = cJSON_CreateObject();
            cJSON_AddBoolToObject(d, "solved", false);
            cJSON_AddStringToObject(d, "status", verdict_status_string(res.status));
            cJSON_AddStringToObject(d, "message", res.message);
            return ret_ok(d);
        }
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/resolution") == 0) {
        if (req) cJSON_Delete(req);
        if (!g_wasm_gs.solved) return ret_err(409, "CASE_NOT_SOLVED", "Case not solved yet.");
        return ret_ok(json_build_resolution(&g_wasm_gs));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/statistics") == 0) {
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_statistics(&g_wasm_gs));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/whatif") == 0) {
        if (req) cJSON_Delete(req);
        if (!g_wasm_gs.whatif.active) return ret_err(409, "WHATIF_NOT_ACTIVE", "What-if not active.");
        return ret_ok(json_build_whatif_state(&g_wasm_gs, "What-if active."));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/whatif/enter") == 0) {
        char msg[256] = {0};
        if (req) cJSON_Delete(req);
        if (!game_enter_whatif(&g_wasm_gs, msg, sizeof(msg))) return ret_err(409, "WHATIF_ERROR", msg);
        return ret_ok(json_build_whatif_state(&g_wasm_gs, msg));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/whatif/remove") == 0) {
        const cJSON *lid = req ? cJSON_GetObjectItemCaseSensitive(req, "link_id") : NULL;
        WhatIfLinkResult res;
        if (!cJSON_IsString(lid)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_LINK", "Missing link_id.");
        }
        if (!game_whatif_remove_link(&g_wasm_gs, lid->valuestring, &res)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "WHATIF_ERROR", res.message);
        }
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_whatif_state(&g_wasm_gs, res.message));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/whatif/restore") == 0) {
        const cJSON *lid = req ? cJSON_GetObjectItemCaseSensitive(req, "link_id") : NULL;
        WhatIfLinkResult res;
        if (!cJSON_IsString(lid)) {
            if (req) cJSON_Delete(req);
            return ret_err(400, "INVALID_LINK", "Missing link_id.");
        }
        if (!game_whatif_restore_link(&g_wasm_gs, lid->valuestring, &res)) {
            if (req) cJSON_Delete(req);
            return ret_err(403, "WHATIF_ERROR", res.message);
        }
        if (req) cJSON_Delete(req);
        return ret_ok(json_build_whatif_state(&g_wasm_gs, res.message));
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/whatif/exit") == 0) {
        char msg[256] = {0};
        if (req) cJSON_Delete(req);
        if (!game_exit_whatif(&g_wasm_gs, msg, sizeof(msg))) return ret_err(409, "WHATIF_ERROR", msg);
        return ret_ok(json_build_state(&g_wasm_gs));
    }

    if (req) cJSON_Delete(req);
    return ret_err(404, "NOT_FOUND", "Unknown API endpoint.");
}
