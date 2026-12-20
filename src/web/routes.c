#include "routes.h"
#include "json_response.h"
#include "../core/bfs.h"
#include "../core/dfs.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MM_MAX_BODY_BYTES (64 * 1024)

static void send_json_raw(struct mg_connection *conn, int status_code,
                          const char *status_text, char *json_str) {
    size_t len;
    if (!json_str) {
        static const char fallback[] = "{\"ok\":false,\"error\":{\"code\":\"OOM\",\"message\":\"Out of memory\"}}";
        mg_printf(conn,
                  "HTTP/1.1 500 Internal Server Error\r\n"
                  "Content-Type: application/json; charset=utf-8\r\n"
                  "Access-Control-Allow-Origin: *\r\n"
                  "Content-Length: %lu\r\n"
                  "Connection: close\r\n\r\n%s",
                  (unsigned long)(sizeof(fallback) - 1u), fallback);
        return;
    }
    len = strlen(json_str);
    mg_printf(conn,
              "HTTP/1.1 %d %s\r\n"
              "Content-Type: application/json; charset=utf-8\r\n"
              "Access-Control-Allow-Origin: *\r\n"
              "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
              "Access-Control-Allow-Headers: Content-Type\r\n"
              "Content-Length: %lu\r\n"
              "Connection: close\r\n\r\n",
              status_code, status_text, (unsigned long)len);
    mg_write(conn, json_str, len);
    free(json_str);
}

static void send_ok(struct mg_connection *conn, cJSON *data) {
    send_json_raw(conn, 200, "OK", json_resp_ok_string(data));
}

static void send_err(struct mg_connection *conn, int status_code,
                     const char *status_text, const char *code, const char *msg) {
    send_json_raw(conn, status_code, status_text, json_resp_error_string(code, msg));
}

static bool read_json_body(struct mg_connection *conn, cJSON **out_json,
                           bool allow_empty, char *err_buf, size_t err_cap) {
    char buf[MM_MAX_BODY_BYTES + 1];
    int total = 0;
    int n;

    *out_json = NULL;
    while (total < MM_MAX_BODY_BYTES) {
        n = mg_read(conn, buf + total, (size_t)(MM_MAX_BODY_BYTES - total));
        if (n <= 0) {
            break;
        }
        total += n;
    }
    buf[total] = '\0';

    if (total == 0) {
        if (allow_empty) {
            *out_json = cJSON_CreateObject();
            return (*out_json != NULL);
        }
        snprintf(err_buf, err_cap, "Request body is required.");
        return false;
    }

    *out_json = cJSON_Parse(buf);
    if (!*out_json || !cJSON_IsObject(*out_json)) {
        cJSON_Delete(*out_json);
        *out_json = NULL;
        snprintf(err_buf, err_cap, "Request body must be a valid JSON object.");
        return false;
    }
    return true;
}

static const char *get_req_str(const cJSON *obj, const char *key) {
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (!item || !cJSON_IsString(item) || !item->valuestring || item->valuestring[0] == '\0') {
        return NULL;
    }
    return item->valuestring;
}

static bool require_method(struct mg_connection *conn, const char *actual, const char *expected) {
    if (strcmp(actual, expected) != 0) {
        send_err(conn, 405, "Method Not Allowed", "METHOD_NOT_ALLOWED",
                 "Unsupported HTTP method for this endpoint.");
        return false;
    }
    return true;
}

static bool require_dsa_lab(struct mg_connection *conn, const GameState *gs, bool allow_whatif) {
    if (game_shows_dsa_details(gs) || (allow_whatif && gs->whatif.active)) {
        return true;
    }
    send_err(conn, 403, "Forbidden", "FORBIDDEN_IN_PLAYER_MODE",
             "This endpoint is only available in DSA Lab Mode.");
    return false;
}

static void handle_health(struct mg_connection *conn, WebServerContext *ctx) {
    cJSON *data = cJSON_CreateObject();
    cJSON_AddStringToObject(data, "status", "ok");
    cJSON_AddStringToObject(data, "active_case_id",
                            ctx->game.case_data ? ctx->game.case_data->id : "");
    cJSON_AddStringToObject(data, "mode",
                            game_shows_dsa_details(&ctx->game) ? "dsa_lab" : "player");
    send_ok(conn, data);
}

static void handle_cases(struct mg_connection *conn, const WebServerContext *ctx) {
    cJSON *arr = cJSON_CreateArray();
    int i;
    for (i = 0; i < ctx->catalog_count; ++i) {
        const CaseCatalogEntry *e = &ctx->catalog[i];
        cJSON *item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "id", e->id);
        cJSON_AddStringToObject(item, "title", e->title);
        cJSON_AddStringToObject(item, "difficulty", e->difficulty);
        cJSON_AddStringToObject(item, "estimated_duration", e->estimated_duration);
        cJSON_AddStringToObject(item, "briefing", e->briefing);
        cJSON_AddNumberToObject(item, "suspect_count", e->suspect_count);
        cJSON_AddNumberToObject(item, "location_count", e->location_count);
        cJSON_AddNumberToObject(item, "playable_evidence_count", e->playable_evidence_count);
        cJSON_AddItemToArray(arr, item);
    }
    send_ok(conn, arr);
}

static void handle_case_start(struct mg_connection *conn, WebServerContext *ctx) {
    cJSON *body = NULL;
    char err[256];
    const char *case_id;

    if (!read_json_body(conn, &body, true, err, sizeof(err))) {
        send_err(conn, 400, "Bad Request", "INVALID_JSON", err);
        return;
    }
    case_id = get_req_str(body, "case_id");
    if (!case_id && ctx->catalog_count > 0) {
        case_id = ctx->catalog[0].id;
    }
    if (!case_id || !web_context_load_case_by_id(ctx, case_id, err, sizeof(err))) {
        cJSON_Delete(body);
        send_err(conn, 404, "Not Found", "CASE_NOT_FOUND",
                 case_id ? err : "No cases available.");
        return;
    }
    cJSON_Delete(body);
    send_ok(conn, json_build_state(&ctx->game));
}

static void handle_mode(struct mg_connection *conn, WebServerContext *ctx) {
    cJSON *body = NULL;
    char err[256];
    const char *mode_str;

    if (!read_json_body(conn, &body, false, err, sizeof(err))) {
        send_err(conn, 400, "Bad Request", "INVALID_JSON", err);
        return;
    }
    mode_str = get_req_str(body, "mode");
    if (!mode_str) {
        cJSON_Delete(body);
        send_err(conn, 400, "Bad Request", "INVALID_PARAMETER",
                 "Missing 'mode' ('player' or 'dsa_lab').");
        return;
    }
    if (strcmp(mode_str, "player") == 0) {
        game_set_mode(&ctx->game, GAME_MODE_PLAYER);
    } else if (strcmp(mode_str, "dsa_lab") == 0) {
        game_set_mode(&ctx->game, GAME_MODE_DSA_LAB);
    } else {
        cJSON_Delete(body);
        send_err(conn, 400, "Bad Request", "INVALID_MODE",
                 "Mode must be 'player' or 'dsa_lab'.");
        return;
    }
    cJSON_Delete(body);
    send_ok(conn, json_build_state(&ctx->game));
}

static void handle_location_action(struct mg_connection *conn, WebServerContext *ctx) {
    cJSON *body = NULL;
    char err[256];
    const char *action_id;
    LocationActionResult res;
    cJSON *data;
    const Case *c = ctx->game.case_data;
    cJSON *unlocked_arr;
    int i;

    if (!read_json_body(conn, &body, false, err, sizeof(err))) {
        send_err(conn, 400, "Bad Request", "INVALID_JSON", err);
        return;
    }
    action_id = get_req_str(body, "action_id");
    if (!action_id) {
        cJSON_Delete(body);
        send_err(conn, 400, "Bad Request", "INVALID_PARAMETER", "Missing 'action_id'.");
        return;
    }
    if (!game_perform_location_action(&ctx->game, action_id, &res)) {
        int status = (ctx->game.solved && !ctx->game.whatif.active) ? 409 : 404;
        const char *st_txt = (status == 409) ? "Conflict" : "Not Found";
        cJSON_Delete(body);
        send_err(conn, status, st_txt, "ACTION_FAILED", res.message);
        return;
    }
    cJSON_Delete(body);

    data = cJSON_CreateObject();
    cJSON_AddBoolToObject(data, "success", 1);
    cJSON_AddBoolToObject(data, "newly_completed", res.newly_completed ? 1 : 0);
    cJSON_AddStringToObject(data, "message", res.message);

    unlocked_arr = cJSON_CreateArray();
    for (i = 0; i < c->evidence_count; ++i) {
        if (c->evidence[i].requires_unlock && c->evidence[i].unlock_action_id &&
            strcmp(c->evidence[i].unlock_action_id, action_id) == 0) {
            cJSON *stub = cJSON_CreateObject();
            cJSON_AddStringToObject(stub, "id", c->evidence[i].id);
            cJSON_AddStringToObject(stub, "title", c->evidence[i].title);
            cJSON_AddItemToArray(unlocked_arr, stub);
        }
    }
    cJSON_AddItemToObject(data, "unlocked_evidence", unlocked_arr);
    send_ok(conn, data);
}

static void handle_evidence_inspect(struct mg_connection *conn, WebServerContext *ctx) {
    cJSON *body = NULL;
    char err[256];
    const char *ev_id;
    InspectResult res;
    const Evidence *ev;
    const Case *c = ctx->game.case_data;
    cJSON *data;
    cJSON *ev_obj;

    if (!read_json_body(conn, &body, false, err, sizeof(err))) {
        send_err(conn, 400, "Bad Request", "INVALID_JSON", err);
        return;
    }
    ev_id = get_req_str(body, "evidence_id");
    if (!ev_id) {
        cJSON_Delete(body);
        send_err(conn, 400, "Bad Request", "INVALID_PARAMETER", "Missing 'evidence_id'.");
        return;
    }

    if (!game_inspect_evidence(&ctx->game, ev_id, &res)) {
        cJSON_Delete(body);
        if (res.blocked_by_condition) {
            send_err(conn, 403, "Forbidden", "EVIDENCE_LOCKED", res.message);
        } else if (strstr(res.message, "sealed") != NULL ||
                   strstr(res.message, "locked") != NULL) {
            send_err(conn, 403, "Forbidden", "EPILOGUE_SEALED", res.message);
        } else {
            send_err(conn, 404, "Not Found", "EVIDENCE_NOT_FOUND", res.message);
        }
        return;
    }
    cJSON_Delete(body);

    ev = &c->evidence[res.evidence_index];
    data = cJSON_CreateObject();
    ev_obj = cJSON_CreateObject();
    cJSON_AddStringToObject(ev_obj, "id", ev->id);
    cJSON_AddStringToObject(ev_obj, "title", ev->title);
    cJSON_AddStringToObject(ev_obj, "location_id", c->locations[ev->location_index].id);
    cJSON_AddStringToObject(ev_obj, "location_name", c->locations[ev->location_index].name);
    cJSON_AddStringToObject(ev_obj, "text", ev->text);
    cJSON_AddBoolToObject(ev_obj, "newly_discovered", res.newly_discovered ? 1 : 0);
    cJSON_AddItemToObject(data, "evidence", ev_obj);

    if (game_shows_dsa_details(&ctx->game)) {
        cJSON_AddItemToObject(data, "hash_trace", json_build_hash_trace(&res.hash_trace));
    }
    send_ok(conn, data);
}

static void handle_interrogation_start(struct mg_connection *conn, WebServerContext *ctx) {
    cJSON *body = NULL;
    char err[256];
    const char *suspect_id;
    int node_idx;

    if (!read_json_body(conn, &body, false, err, sizeof(err))) {
        send_err(conn, 400, "Bad Request", "INVALID_JSON", err);
        return;
    }
    suspect_id = get_req_str(body, "suspect_id");
    if (!suspect_id) {
        cJSON_Delete(body);
        send_err(conn, 400, "Bad Request", "INVALID_PARAMETER", "Missing 'suspect_id'.");
        return;
    }

    node_idx = game_start_interrogation(&ctx->game, suspect_id);
    cJSON_Delete(body);
    if (node_idx < 0) {
        send_err(conn, 404, "Not Found", "SUSPECT_NOT_FOUND",
                 "Unknown suspect ID or no dialogue available.");
        return;
    }
    send_ok(conn, json_build_dialogue_node(&ctx->game, node_idx));
}

static void handle_interrogation_choose(struct mg_connection *conn, WebServerContext *ctx) {
    cJSON *body = NULL;
    char err[256];
    const char *node_id;
    const cJSON *choice_item;
    int cur_idx;
    DialogueStepResult step;

    if (!read_json_body(conn, &body, false, err, sizeof(err))) {
        send_err(conn, 400, "Bad Request", "INVALID_JSON", err);
        return;
    }
    node_id = get_req_str(body, "node_id");
    choice_item = cJSON_GetObjectItemCaseSensitive(body, "choice_index");
    if (!node_id || !choice_item || !cJSON_IsNumber(choice_item)) {
        cJSON_Delete(body);
        send_err(conn, 400, "Bad Request", "INVALID_PARAMETER",
                 "Missing 'node_id' or numeric 'choice_index'.");
        return;
    }

    cur_idx = dialogue_find_node_index(ctx->game.case_data, node_id);
    if (cur_idx < 0) {
        cJSON_Delete(body);
        send_err(conn, 404, "Not Found", "NODE_NOT_FOUND", "Unknown dialogue node ID.");
        return;
    }

    if (!game_interrogate_choose(&ctx->game, cur_idx, choice_item->valueint, &step)) {
        cJSON_Delete(body);
        if (ctx->game.solved && !ctx->game.whatif.active) {
            send_err(conn, 409, "Conflict", "SOLVED_STATE_LOCKED", step.message);
        } else if (step.locked) {
            send_err(conn, 403, "Forbidden", "CHOICE_LOCKED", step.message);
        } else {
            send_err(conn, 400, "Bad Request", "INVALID_CHOICE", step.message);
        }
        return;
    }
    cJSON_Delete(body);
    send_ok(conn, json_build_dialogue_node(&ctx->game, step.next_node_index));
}

static void handle_interrogation_present(struct mg_connection *conn, WebServerContext *ctx) {
    cJSON *body = NULL;
    char err[256];
    const char *suspect_id;
    const char *node_id;
    const char *ev_id;
    int node_idx;
    ContradictionResult cr;
    cJSON *data;

    if (!read_json_body(conn, &body, false, err, sizeof(err))) {
        send_err(conn, 400, "Bad Request", "INVALID_JSON", err);
        return;
    }
    suspect_id = get_req_str(body, "suspect_id");
    node_id = get_req_str(body, "node_id");
    ev_id = get_req_str(body, "evidence_id");
    if (!suspect_id || !node_id || !ev_id) {
        cJSON_Delete(body);
        send_err(conn, 400, "Bad Request", "INVALID_PARAMETER",
                 "Missing 'suspect_id', 'node_id', or 'evidence_id'.");
        return;
    }

    if (ctx->game.solved && !ctx->game.whatif.active) {
        cJSON_Delete(body);
        send_err(conn, 409, "Conflict", "SOLVED_STATE_LOCKED",
                 "Case is already solved; solved investigation is locked.");
        return;
    }

    node_idx = dialogue_find_node_index(ctx->game.case_data, node_id);
    if (node_idx < 0) {
        cJSON_Delete(body);
        send_err(conn, 404, "Not Found", "NODE_NOT_FOUND", "Unknown dialogue node ID.");
        return;
    }

    {
        int kind = 0, ev_idx = -1;
        if (!game_lookup_id(&ctx->game, ev_id, &kind, &ev_idx, NULL) ||
            kind != HASH_KIND_EVIDENCE) {
            cJSON_Delete(body);
            send_err(conn, 404, "Not Found", "EVIDENCE_NOT_FOUND", "Unknown evidence ID.");
            return;
        }
        if (!ctx->game.evidence_discovered[ev_idx]) {
            cJSON_Delete(body);
            send_err(conn, 403, "Forbidden", "EVIDENCE_NOT_DISCOVERED",
                     "You must inspect this evidence before presenting it.");
            return;
        }
    }

    (void)game_interrogate_present_evidence(&ctx->game, suspect_id, node_idx, ev_id, &cr);
    cJSON_Delete(body);

    data = cJSON_CreateObject();
    cJSON_AddBoolToObject(data, "matched", cr.matched ? 1 : 0);
    cJSON_AddBoolToObject(data, "newly_discovered", cr.newly_discovered ? 1 : 0);
    cJSON_AddStringToObject(data, "message", cr.message);
    if (cr.matched) {
        cJSON_AddStringToObject(data, "contradiction_id", cr.contradiction_id);
        cJSON_AddStringToObject(data, "finding_text", cr.finding_text);
        if (cr.unlocked_node_index >= 0) {
            cJSON_AddItemToObject(data, "unlocked_node",
                                  json_build_dialogue_node(&ctx->game, cr.unlocked_node_index));
        }
    }
    send_ok(conn, data);
}

static void handle_connection_create(struct mg_connection *conn, WebServerContext *ctx) {
    cJSON *body = NULL;
    char err[256];
    const char *ev_a;
    const char *ev_b;
    const char *relation;
    ConnectResult res;
    cJSON *data;

    if (!read_json_body(conn, &body, false, err, sizeof(err))) {
        send_err(conn, 400, "Bad Request", "INVALID_JSON", err);
        return;
    }
    ev_a = get_req_str(body, "evidence_a_id");
    ev_b = get_req_str(body, "evidence_b_id");
    relation = get_req_str(body, "relation");
    if (!ev_a || !ev_b || !relation) {
        cJSON_Delete(body);
        send_err(conn, 400, "Bad Request", "INVALID_PARAMETER",
                 "Missing 'evidence_a_id', 'evidence_b_id', or 'relation'.");
        return;
    }

    if (ctx->game.solved && !ctx->game.whatif.active) {
        cJSON_Delete(body);
        send_err(conn, 409, "Conflict", "SOLVED_STATE_LOCKED",
                 "Case is already solved. Enter What-if Analysis to modify connections.");
        return;
    }

    if (!game_connect_evidence(&ctx->game, ev_a, ev_b, relation, &res)) {
        cJSON_Delete(body);
        send_err(conn, 400, "Bad Request", "CONNECTION_REJECTED", res.message);
        return;
    }
    cJSON_Delete(body);

    data = cJSON_CreateObject();
    cJSON_AddBoolToObject(data, "accepted", 1);
    cJSON_AddStringToObject(data, "link_id", res.link_id);
    cJSON_AddStringToObject(data, "consequence", res.consequence);
    cJSON_AddStringToObject(data, "message", res.message);

    if (game_shows_dsa_details(&ctx->game) || ctx->game.whatif.active) {
        cJSON_AddNumberToObject(data, "candidate_count", res.updated_candidates.count);
        cJSON_AddBoolToObject(data, "proof_satisfied", res.proof_currently_satisfied ? 1 : 0);
        cJSON_AddItemToObject(data, "hash_trace_a", json_build_hash_trace(&res.hash_trace_a));
        cJSON_AddItemToObject(data, "hash_trace_b", json_build_hash_trace(&res.hash_trace_b));
    }
    send_ok(conn, data);
}

static void handle_undo(struct mg_connection *conn, WebServerContext *ctx) {
    UndoResult res;
    cJSON *data;

    if (ctx->game.solved && !ctx->game.whatif.active) {
        send_err(conn, 409, "Conflict", "SOLVED_STATE_LOCKED",
                 "Case is already solved. Enter What-if Analysis to modify connections.");
        return;
    }

    if (!game_undo(&ctx->game, &res)) {
        send_err(conn, 400, "Bad Request", "UNDO_FAILED", res.message);
        return;
    }

    data = cJSON_CreateObject();
    cJSON_AddBoolToObject(data, "undone", 1);
    cJSON_AddStringToObject(data, "link_id", res.popped.link_id);
    cJSON_AddStringToObject(data, "message", res.message);
    cJSON_AddNumberToObject(data, "stack_size", stack_size(&ctx->game.history_stack));
    if (game_shows_dsa_details(&ctx->game) || ctx->game.whatif.active) {
        cJSON_AddNumberToObject(data, "candidate_count", res.updated_candidates.count);
        cJSON_AddBoolToObject(data, "proof_satisfied", res.proof_currently_satisfied ? 1 : 0);
    }
    send_ok(conn, data);
}

static void handle_hypothesis_create(struct mg_connection *conn, WebServerContext *ctx) {
    cJSON *body = NULL;
    char err[256];
    const char *ev_id;
    const char *suspect_id;
    const char *note;
    Hypothesis created;
    cJSON *data;

    if (!read_json_body(conn, &body, false, err, sizeof(err))) {
        send_err(conn, 400, "Bad Request", "INVALID_JSON", err);
        return;
    }
    ev_id = get_req_str(body, "evidence_id");
    suspect_id = get_req_str(body, "suspect_id");
    note = get_req_str(body, "note");
    if (!ev_id || !suspect_id) {
        cJSON_Delete(body);
        send_err(conn, 400, "Bad Request", "INVALID_PARAMETER",
                 "Missing 'evidence_id' or 'suspect_id'.");
        return;
    }

    if (ctx->game.solved || ctx->game.whatif.active) {
        cJSON_Delete(body);
        send_err(conn, 409, "Conflict", "HYPOTHESIS_LOCKED",
                 "Hypotheses cannot be modified after solving or during What-if Analysis.");
        return;
    }

    if (!game_create_hypothesis(&ctx->game, ev_id, suspect_id, note,
                                &created, err, sizeof(err))) {
        cJSON_Delete(body);
        send_err(conn, 400, "Bad Request", "HYPOTHESIS_REJECTED", err);
        return;
    }
    cJSON_Delete(body);

    data = cJSON_CreateObject();
    cJSON_AddNumberToObject(data, "id", created.id);
    cJSON_AddStringToObject(data, "evidence_id", created.evidence_id);
    cJSON_AddStringToObject(data, "suspect_id", created.suspect_id);
    cJSON_AddStringToObject(data, "note", created.note);
    cJSON_AddBoolToObject(data, "verified", 0);
    send_ok(conn, data);
}

static void handle_hypothesis_remove(struct mg_connection *conn, WebServerContext *ctx) {
    cJSON *body = NULL;
    char err[256];
    const cJSON *id_item;

    if (!read_json_body(conn, &body, false, err, sizeof(err))) {
        send_err(conn, 400, "Bad Request", "INVALID_JSON", err);
        return;
    }
    id_item = cJSON_GetObjectItemCaseSensitive(body, "hypothesis_id");
    if (!id_item || !cJSON_IsNumber(id_item)) {
        cJSON_Delete(body);
        send_err(conn, 400, "Bad Request", "INVALID_PARAMETER",
                 "Missing numeric 'hypothesis_id'.");
        return;
    }

    if (ctx->game.solved || ctx->game.whatif.active) {
        cJSON_Delete(body);
        send_err(conn, 409, "Conflict", "HYPOTHESIS_LOCKED",
                 "Hypotheses cannot be modified after solving or during What-if Analysis.");
        return;
    }

    if (!game_remove_hypothesis(&ctx->game, id_item->valueint, err, sizeof(err))) {
        cJSON_Delete(body);
        send_err(conn, 404, "Not Found", "HYPOTHESIS_NOT_FOUND", err);
        return;
    }
    cJSON_Delete(body);

    {
        cJSON *data = cJSON_CreateObject();
        cJSON_AddBoolToObject(data, "removed", 1);
        send_ok(conn, data);
    }
}

static void handle_graph_bfs(struct mg_connection *conn, WebServerContext *ctx) {
    cJSON *body = NULL;
    char err[256];
    const char *src_id;
    const char *dst_id;
    BFSResult res;
    BFSStatus st;

    if (!require_dsa_lab(conn, &ctx->game, true)) {
        return;
    }
    if (!read_json_body(conn, &body, false, err, sizeof(err))) {
        send_err(conn, 400, "Bad Request", "INVALID_JSON", err);
        return;
    }
    src_id = get_req_str(body, "source_id");
    dst_id = get_req_str(body, "destination_id");
    if (!src_id || !dst_id) {
        cJSON_Delete(body);
        send_err(conn, 400, "Bad Request", "INVALID_PARAMETER",
                 "Missing 'source_id' or 'destination_id'.");
        return;
    }

    st = game_find_shortest_path(&ctx->game, src_id, dst_id, &res);
    cJSON_Delete(body);
    if (st == BFS_ERR_HIDDEN_VERTEX) {
        send_err(conn, 403, "Forbidden", "HIDDEN_VERTEX",
                 "Source and destination vertices must be visible on the board.");
        return;
    }
    if (st == BFS_ERR_INVALID_VERTEX) {
        send_err(conn, 404, "Not Found", "VERTEX_NOT_FOUND",
                 "Unknown source or destination vertex ID.");
        return;
    }
    send_ok(conn, json_build_bfs_result(&ctx->game, &res));
}

static void handle_graph_dfs(struct mg_connection *conn, WebServerContext *ctx) {
    cJSON *body = NULL;
    char err[256];
    const char *start_id;
    DFSTrace tr;
    DFSStatus st;

    if (!require_dsa_lab(conn, &ctx->game, true)) {
        return;
    }
    if (!read_json_body(conn, &body, false, err, sizeof(err))) {
        send_err(conn, 400, "Bad Request", "INVALID_JSON", err);
        return;
    }
    start_id = get_req_str(body, "start_id");
    if (!start_id) {
        cJSON_Delete(body);
        send_err(conn, 400, "Bad Request", "INVALID_PARAMETER", "Missing 'start_id'.");
        return;
    }

    st = game_dfs_from(&ctx->game, start_id, &tr);
    cJSON_Delete(body);
    if (st == DFS_ERR_HIDDEN_VERTEX) {
        send_err(conn, 403, "Forbidden", "HIDDEN_VERTEX",
                 "Start vertex must be visible on the board.");
        return;
    }
    if (st == DFS_ERR_INVALID_VERTEX) {
        send_err(conn, 404, "Not Found", "VERTEX_NOT_FOUND", "Unknown start vertex ID.");
        return;
    }
    send_ok(conn, json_build_dfs_trace(&ctx->game, &tr));
}

static void handle_dsa_hash(struct mg_connection *conn, WebServerContext *ctx) {
    const struct mg_request_info *ri = mg_get_request_info(conn);
    HashProbeTrace trace;
    bool has_probe = false;

    if (!require_dsa_lab(conn, &ctx->game, false)) {
        return;
    }
    if (ri->query_string && ri->query_string[0] != '\0') {
        char key_buf[64];
        if (mg_get_var(ri->query_string, strlen(ri->query_string),
                       "key", key_buf, sizeof(key_buf)) > 0) {
            int kind = 0, idx = -1;
            (void)game_lookup_id(&ctx->game, key_buf, &kind, &idx, &trace);
            has_probe = true;
        }
    }
    send_ok(conn, json_build_hash_table(&ctx->game, has_probe ? &trace : NULL));
}

static void handle_accuse(struct mg_connection *conn, WebServerContext *ctx) {
    cJSON *body = NULL;
    char err[256];
    const char *suspect_id;
    const char *method_id;
    const cJSON *cited_arr;
    const char *cited_ids[MM_MAX_LINKS];
    int cited_count = 0;
    int i;
    VerdictResult vr;
    cJSON *data;

    if (!read_json_body(conn, &body, false, err, sizeof(err))) {
        send_err(conn, 400, "Bad Request", "INVALID_JSON", err);
        return;
    }
    suspect_id = get_req_str(body, "suspect_id");
    method_id = get_req_str(body, "method_id");
    cited_arr = cJSON_GetObjectItemCaseSensitive(body, "cited_link_ids");
    if (!suspect_id || !method_id || !cited_arr || !cJSON_IsArray(cited_arr)) {
        cJSON_Delete(body);
        send_err(conn, 400, "Bad Request", "INVALID_PARAMETER",
                 "Missing 'suspect_id', 'method_id', or 'cited_link_ids' array.");
        return;
    }

    cited_count = cJSON_GetArraySize(cited_arr);
    if (cited_count > MM_MAX_LINKS) {
        cJSON_Delete(body);
        send_err(conn, 400, "Bad Request", "TOO_MANY_LINKS", "Too many cited links.");
        return;
    }
    for (i = 0; i < cited_count; ++i) {
        const cJSON *item = cJSON_GetArrayItem(cited_arr, i);
        if (!cJSON_IsString(item) || !item->valuestring) {
            cJSON_Delete(body);
            send_err(conn, 400, "Bad Request", "INVALID_PARAMETER",
                     "cited_link_ids must contain strings.");
            return;
        }
        cited_ids[i] = item->valuestring;
    }

    game_accuse(&ctx->game, suspect_id, method_id, cited_ids, cited_count, &vr);
    cJSON_Delete(body);

    if (vr.status == VERDICT_ERR_INVALID_INPUT) {
        send_err(conn, 400, "Bad Request", "INVALID_ACCUSATION", vr.message);
        return;
    }
    if (vr.status == VERDICT_ERR_UNVALIDATED_LINK) {
        send_err(conn, 403, "Forbidden", "UNVALIDATED_LINK", vr.message);
        return;
    }

    data = cJSON_CreateObject();
    cJSON_AddStringToObject(data, "status", verdict_status_string(vr.status));
    cJSON_AddBoolToObject(data, "solved", (vr.status == VERDICT_SOLVED) ? 1 : 0);
    cJSON_AddStringToObject(data, "message", vr.message);

    if (game_shows_dsa_details(&ctx->game)) {
        cJSON_AddNumberToObject(data, "remaining_candidate_count", vr.remaining_candidates.count);
    }

    if (vr.status == VERDICT_SOLVED) {
        if (vr.epilogue_evidence_index >= 0) {
            const Evidence *ep = &ctx->game.case_data->evidence[vr.epilogue_evidence_index];
            cJSON *ep_obj = cJSON_CreateObject();
            cJSON_AddStringToObject(ep_obj, "id", ep->id);
            cJSON_AddStringToObject(ep_obj, "title", ep->title);
            cJSON_AddStringToObject(ep_obj, "text", ep->text);
            cJSON_AddItemToObject(data, "epilogue", ep_obj);
        }
        if (vr.walkthrough) {
            cJSON_AddStringToObject(data, "walkthrough", vr.walkthrough);
        }
        cJSON_AddItemToObject(data, "statistics", json_build_statistics(&ctx->game));
    }

    send_ok(conn, data);
}

static void handle_whatif_toggle(struct mg_connection *conn, WebServerContext *ctx, bool is_remove) {
    cJSON *body = NULL;
    char err[256];
    const char *link_id;
    WhatIfLinkResult res;

    if (!read_json_body(conn, &body, false, err, sizeof(err))) {
        send_err(conn, 400, "Bad Request", "INVALID_JSON", err);
        return;
    }
    link_id = get_req_str(body, "link_id");
    if (!link_id) {
        cJSON_Delete(body);
        send_err(conn, 400, "Bad Request", "INVALID_PARAMETER", "Missing 'link_id'.");
        return;
    }

    if (!ctx->game.whatif.active) {
        cJSON_Delete(body);
        send_err(conn, 409, "Conflict", "WHATIF_NOT_ACTIVE",
                 "What-if Analysis Mode is not active.");
        return;
    }

    if (is_remove) {
        if (!game_whatif_remove_link(&ctx->game, link_id, &res)) {
            cJSON_Delete(body);
            send_err(conn, 400, "Bad Request", "WHATIF_REMOVE_FAILED", res.message);
            return;
        }
    } else {
        if (!game_whatif_restore_link(&ctx->game, link_id, &res)) {
            cJSON_Delete(body);
            send_err(conn, 400, "Bad Request", "WHATIF_RESTORE_FAILED", res.message);
            return;
        }
    }
    cJSON_Delete(body);
    send_ok(conn, json_build_whatif_state(&ctx->game, res.message));
}

int web_api_handler(struct mg_connection *conn, void *cbdata) {
    WebServerContext *ctx = (WebServerContext *)cbdata;
    const struct mg_request_info *ri = mg_get_request_info(conn);
    const char *uri = ri->local_uri ? ri->local_uri : "";
    const char *method = ri->request_method ? ri->request_method : "GET";

    if (strcmp(method, "OPTIONS") == 0) {
        mg_printf(conn,
                  "HTTP/1.1 204 No Content\r\n"
                  "Access-Control-Allow-Origin: *\r\n"
                  "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
                  "Access-Control-Allow-Headers: Content-Type\r\n"
                  "Connection: close\r\n\r\n");
        return 1;
    }

    web_context_lock(ctx);

    if (strcmp(uri, "/api/health") == 0) {
        if (require_method(conn, method, "GET")) {
            handle_health(conn, ctx);
        }
    } else if (strcmp(uri, "/api/cases") == 0) {
        if (require_method(conn, method, "GET")) {
            handle_cases(conn, ctx);
        }
    } else if (strcmp(uri, "/api/case/start") == 0) {
        if (require_method(conn, method, "POST")) {
            handle_case_start(conn, ctx);
        }
    } else if (strcmp(uri, "/api/state") == 0) {
        if (require_method(conn, method, "GET")) {
            send_ok(conn, json_build_state(&ctx->game));
        }
    } else if (strcmp(uri, "/api/reset") == 0) {
        if (require_method(conn, method, "POST")) {
            game_reset(&ctx->game);
            send_ok(conn, json_build_state(&ctx->game));
        }
    } else if (strcmp(uri, "/api/mode") == 0) {
        if (require_method(conn, method, "POST")) {
            handle_mode(conn, ctx);
        }
    } else if (strcmp(uri, "/api/locations") == 0) {
        if (require_method(conn, method, "GET")) {
            send_ok(conn, json_build_locations(&ctx->game));
        }
    } else if (strcmp(uri, "/api/location/action") == 0) {
        if (require_method(conn, method, "POST")) {
            handle_location_action(conn, ctx);
        }
    } else if (strcmp(uri, "/api/suspects") == 0) {
        if (require_method(conn, method, "GET")) {
            send_ok(conn, json_build_suspects(&ctx->game));
        }
    } else if (strcmp(uri, "/api/evidence/inspect") == 0) {
        if (require_method(conn, method, "POST")) {
            handle_evidence_inspect(conn, ctx);
        }
    } else if (strcmp(uri, "/api/evidence/collected") == 0) {
        if (require_method(conn, method, "GET")) {
            send_ok(conn, json_build_collected_evidence(&ctx->game));
        }
    } else if (strcmp(uri, "/api/interrogation/start") == 0) {
        if (require_method(conn, method, "POST")) {
            handle_interrogation_start(conn, ctx);
        }
    } else if (strcmp(uri, "/api/interrogation/choose") == 0) {
        if (require_method(conn, method, "POST")) {
            handle_interrogation_choose(conn, ctx);
        }
    } else if (strcmp(uri, "/api/interrogation/present") == 0) {
        if (require_method(conn, method, "POST")) {
            handle_interrogation_present(conn, ctx);
        }
    } else if (strcmp(uri, "/api/contradictions") == 0) {
        if (require_method(conn, method, "GET")) {
            send_ok(conn, json_build_contradictions(&ctx->game));
        }
    } else if (strcmp(uri, "/api/connection/create") == 0) {
        if (require_method(conn, method, "POST")) {
            handle_connection_create(conn, ctx);
        }
    } else if (strcmp(uri, "/api/connections") == 0) {
        if (require_method(conn, method, "GET")) {
            send_ok(conn, json_build_connections(&ctx->game));
        }
    } else if (strcmp(uri, "/api/undo") == 0) {
        if (require_method(conn, method, "POST")) {
            handle_undo(conn, ctx);
        }
    } else if (strcmp(uri, "/api/hypothesis/create") == 0) {
        if (require_method(conn, method, "POST")) {
            handle_hypothesis_create(conn, ctx);
        }
    } else if (strcmp(uri, "/api/hypothesis/remove") == 0) {
        if (require_method(conn, method, "POST")) {
            handle_hypothesis_remove(conn, ctx);
        }
    } else if (strcmp(uri, "/api/hypotheses") == 0) {
        if (require_method(conn, method, "GET")) {
            send_ok(conn, json_build_hypotheses(&ctx->game));
        }
    } else if (strcmp(uri, "/api/graph") == 0) {
        if (require_method(conn, method, "GET")) {
            bool inc_idx = game_shows_dsa_details(&ctx->game) || ctx->game.whatif.active;
            send_ok(conn, json_build_graph(&ctx->game, inc_idx));
        }
    } else if (strcmp(uri, "/api/graph/bfs") == 0) {
        if (require_method(conn, method, "POST")) {
            handle_graph_bfs(conn, ctx);
        }
    } else if (strcmp(uri, "/api/graph/dfs") == 0) {
        if (require_method(conn, method, "POST")) {
            handle_graph_dfs(conn, ctx);
        }
    } else if (strcmp(uri, "/api/graph/components") == 0) {
        if (require_method(conn, method, "GET") &&
            require_dsa_lab(conn, &ctx->game, true)) {
            DFSComponentsResult comps;
            if (game_find_components(&ctx->game, &comps)) {
                send_ok(conn, json_build_dfs_components(&ctx->game, &comps));
            } else {
                send_err(conn, 500, "Internal Server Error", "DFS_FAILED",
                         "Failed to compute components.");
            }
        }
    } else if (strcmp(uri, "/api/dsa/hash") == 0) {
        if (require_method(conn, method, "GET")) {
            handle_dsa_hash(conn, ctx);
        }
    } else if (strcmp(uri, "/api/dsa/stack") == 0) {
        if (require_method(conn, method, "GET") &&
            require_dsa_lab(conn, &ctx->game, false)) {
            send_ok(conn, json_build_stack(&ctx->game));
        }
    } else if (strcmp(uri, "/api/dsa/expression-tree") == 0) {
        if (require_method(conn, method, "GET") &&
            require_dsa_lab(conn, &ctx->game, false)) {
            send_ok(conn, json_build_expression_tree(&ctx->game));
        }
    } else if (strcmp(uri, "/api/dsa/candidates") == 0) {
        if (require_method(conn, method, "GET") &&
            require_dsa_lab(conn, &ctx->game, false)) {
            send_ok(conn, json_build_candidates(&ctx->game));
        }
    } else if (strcmp(uri, "/api/dsa/adjacency") == 0) {
        if (require_method(conn, method, "GET") &&
            require_dsa_lab(conn, &ctx->game, false)) {
            send_ok(conn, json_build_adjacency(&ctx->game));
        }
    } else if (strcmp(uri, "/api/hint") == 0) {
        if (require_method(conn, method, "POST")) {
            char hint_buf[320];
            cJSON *data = cJSON_CreateObject();
            (void)game_request_hint(&ctx->game, hint_buf, sizeof(hint_buf));
            cJSON_AddStringToObject(data, "hint", hint_buf);
            cJSON_AddNumberToObject(data, "hints_used", ctx->game.stats.hints_used);
            send_ok(conn, data);
        }
    } else if (strcmp(uri, "/api/accuse") == 0) {
        if (require_method(conn, method, "POST")) {
            handle_accuse(conn, ctx);
        }
    } else if (strcmp(uri, "/api/statistics") == 0) {
        if (require_method(conn, method, "GET")) {
            send_ok(conn, json_build_statistics(&ctx->game));
        }
    } else if (strcmp(uri, "/api/resolution") == 0) {
        if (require_method(conn, method, "GET")) {
            if (!ctx->game.solved) {
                send_err(conn, 409, "Conflict", "CASE_NOT_SOLVED",
                         "Resolution details remain sealed until the case is solved.");
            } else {
                send_ok(conn, json_build_resolution(&ctx->game));
            }
        }
    } else if (strcmp(uri, "/api/whatif") == 0) {
        if (require_method(conn, method, "GET")) {
            if (!ctx->game.whatif.active) {
                send_err(conn, 409, "Conflict", "WHATIF_NOT_ACTIVE",
                         "What-if Analysis Mode is not currently active.");
            } else {
                send_ok(conn, json_build_whatif_state(&ctx->game, "Resumed active What-if Analysis sandbox."));
            }
        }
    } else if (strcmp(uri, "/api/whatif/enter") == 0) {
        if (require_method(conn, method, "POST")) {
            char msg[256];
            if (!game_enter_whatif(&ctx->game, msg, sizeof(msg))) {
                send_err(conn, 409, "Conflict", "WHATIF_UNAVAILABLE", msg);
            } else {
                send_ok(conn, json_build_whatif_state(&ctx->game, msg));
            }
        }
    } else if (strcmp(uri, "/api/whatif/remove") == 0) {
        if (require_method(conn, method, "POST")) {
            handle_whatif_toggle(conn, ctx, true);
        }
    } else if (strcmp(uri, "/api/whatif/restore") == 0) {
        if (require_method(conn, method, "POST")) {
            handle_whatif_toggle(conn, ctx, false);
        }
    } else if (strcmp(uri, "/api/whatif/exit") == 0) {
        if (require_method(conn, method, "POST")) {
            char msg[256];
            if (!game_exit_whatif(&ctx->game, msg, sizeof(msg))) {
                send_err(conn, 409, "Conflict", "WHATIF_NOT_ACTIVE", msg);
            } else {
                send_ok(conn, json_build_whatif_state(&ctx->game, msg));
            }
        }
    } else {
        send_err(conn, 404, "Not Found", "ENDPOINT_NOT_FOUND",
                 "Unknown API endpoint.");
    }

    web_context_unlock(ctx);
    return 1;
}
