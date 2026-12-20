#include "game.h"

#include <stdio.h>
#include <string.h>

static bool lookup_game_accepted_link(const char *token, void *ctx) {
    const GameState *gs = (const GameState *)ctx;
    int i;
    if (!gs || !gs->case_data || !token) {
        return false;
    }
    for (i = 0; i < gs->case_data->link_rule_count; ++i) {
        if (gs->case_data->link_rules[i].id &&
            strcmp(gs->case_data->link_rules[i].id, token) == 0) {
            return gs->link_accepted[i];
        }
    }
    return false;
}

static size_t compute_hash_capacity_for_case(const Case *c) {
    size_t items = 0;
    size_t target;
    if (!c) {
        return 31u;
    }
    items += (size_t)c->evidence_count;
    items += (size_t)c->suspect_count;
    items += (size_t)c->link_rule_count;
    items += (size_t)c->method_count;
    items += (size_t)c->contradiction_count;
    items += (size_t)c->location_action_count;
    /* Keep load factor <= 0.50 (2x items + 3) and minimum prime 31. */
    target = items * 2u + 3u;
    if (target < 31u) {
        target = 31u;
    }
    return hash_next_prime(target);
}

static bool populate_hash_table(GameState *gs) {
    int i;
    if (!gs || !gs->case_data) {
        return false;
    }
    hash_table_clear(&gs->id_table);

    for (i = 0; i < gs->case_data->evidence_count; ++i) {
        if (!hash_table_insert(&gs->id_table, gs->case_data->evidence[i].id,
                               HASH_KIND_EVIDENCE, i, NULL)) {
            return false;
        }
    }
    for (i = 0; i < gs->case_data->suspect_count; ++i) {
        if (!hash_table_insert(&gs->id_table, gs->case_data->suspects[i].id,
                               HASH_KIND_SUSPECT, i, NULL)) {
            return false;
        }
    }
    for (i = 0; i < gs->case_data->link_rule_count; ++i) {
        if (!hash_table_insert(&gs->id_table, gs->case_data->link_rules[i].id,
                               HASH_KIND_LINK, i, NULL)) {
            return false;
        }
    }
    for (i = 0; i < gs->case_data->method_count; ++i) {
        if (!hash_table_insert(&gs->id_table, gs->case_data->methods[i].id,
                               HASH_KIND_METHOD, i, NULL)) {
            return false;
        }
    }
    for (i = 0; i < gs->case_data->contradiction_count; ++i) {
        if (!hash_table_insert(&gs->id_table, gs->case_data->contradictions[i].id,
                               HASH_KIND_CONTRADICTION, i, NULL)) {
            return false;
        }
    }
    for (i = 0; i < gs->case_data->location_action_count; ++i) {
        if (!hash_table_insert(&gs->id_table, gs->case_data->location_actions[i].id,
                               HASH_KIND_ACTION, i, NULL)) {
            return false;
        }
    }
    return true;
}

static int find_location_action_index(const Case *c, const char *action_id) {
    int i;
    if (!c || !action_id) {
        return -1;
    }
    for (i = 0; i < c->location_action_count; ++i) {
        if (c->location_actions[i].id &&
            strcmp(c->location_actions[i].id, action_id) == 0) {
            return i;
        }
    }
    return -1;
}

static int count_playable_evidence(const Case *c) {
    int i;
    int count = 0;
    if (!c) {
        return 0;
    }
    for (i = 0; i < c->evidence_count; ++i) {
        if (!c->evidence[i].is_epilogue) {
            count++;
        }
    }
    return count;
}

static void sync_stats_counters(GameState *gs) {
    int i;
    int playable_disc = 0;
    int valid_conn = 0;
    int interviewed = 0;
    int contra = 0;
    bool red_herring = false;

    if (!gs || !gs->case_data) {
        return;
    }
    for (i = 0; i < gs->case_data->evidence_count; ++i) {
        if (!gs->case_data->evidence[i].is_epilogue && gs->evidence_discovered[i]) {
            playable_disc++;
        }
    }
    for (i = 0; i < gs->case_data->link_rule_count; ++i) {
        if (gs->link_accepted[i]) {
            valid_conn++;
            if (!gs->case_data->link_rules[i].constrains_suspects) {
                red_herring = true;
            }
        }
    }
    for (i = 0; i < gs->case_data->suspect_count; ++i) {
        if (gs->dialogue.suspect_interviewed[i]) {
            interviewed++;
        }
    }
    for (i = 0; i < gs->case_data->contradiction_count; ++i) {
        if (gs->dialogue.contradiction_found[i]) {
            contra++;
        }
    }

    gs->stats.evidence_discovered = playable_disc;
    gs->stats.valid_connections = valid_conn;
    gs->stats.suspects_interviewed = interviewed;
    gs->stats.contradictions_identified = contra;
    gs->stats.red_herring_explained = red_herring;
}

static bool init_graph_vertices(GameState *gs) {
    const Case *c;
    int total_vertices;
    int i;
    int v = 0;

    if (!gs || !gs->case_data) {
        return false;
    }
    c = gs->case_data;
    total_vertices = 1 + c->suspect_count + c->evidence_count;
    if (!graph_init(&gs->graph, total_vertices)) {
        return false;
    }

    graph_set_vertex(&gs->graph, v++, GRAPH_VERTEX_INCIDENT,
                     "INCIDENT",
                     c->incident_label ? c->incident_label : c->title,
                     true);

    for (i = 0; i < c->suspect_count; ++i) {
        graph_set_vertex(&gs->graph, v++, GRAPH_VERTEX_SUSPECT,
                         c->suspects[i].id, c->suspects[i].name, true);
    }

    for (i = 0; i < c->evidence_count; ++i) {
        graph_set_vertex(&gs->graph, v++, GRAPH_VERTEX_EVIDENCE,
                         c->evidence[i].id, c->evidence[i].title, false);
    }

    return true;
}

static bool try_add_dedup_edge(Graph *g, int u, int v, const char *label) {
    GraphEdgeStatus st = graph_add_edge(g, u, v, label);
    return (st == GRAPH_OK || st == GRAPH_ERR_DUPLICATE_EDGE);
}

bool game_rebuild_graph(GameState *gs) {
    const Case *c;
    int i;
    int ev_offset;

    if (!gs || !gs->case_data) {
        return false;
    }
    c = gs->case_data;
    ev_offset = 1 + c->suspect_count;

    graph_clear_edges(&gs->graph);

    for (i = 0; i < c->evidence_count; ++i) {
        graph_set_vertex_visible(&gs->graph, ev_offset + i, gs->evidence_discovered[i]);
    }

    for (i = 0; i < c->link_rule_count; ++i) {
        const LinkRule *rule = &c->link_rules[i];
        int va;
        int vb;

        if (!gs->link_accepted[i]) {
            continue;
        }
        va = graph_find_vertex(&gs->graph, rule->evidence_a_id);
        vb = graph_find_vertex(&gs->graph, rule->evidence_b_id);
        if (va < 0 || vb < 0) {
            return false;
        }

        if (!try_add_dedup_edge(&gs->graph, va, vb, rule->relation_label)) {
            return false;
        }

        if (rule->connect_incident_to_a) {
            if (!try_add_dedup_edge(&gs->graph, 0, va, "observed in")) {
                return false;
            }
        }

        if (rule->constrains_suspects) {
            int s;
            for (s = 0; s < c->suspect_count; ++s) {
                if (suspect_set_contains(&rule->matching_suspects, s)) {
                    if (!try_add_dedup_edge(&gs->graph, vb, 1 + s, "consistent with")) {
                        return false;
                    }
                }
            }
        }
    }
    return true;
}

bool game_init(GameState *gs, const Case *case_data, char *err_buf, int err_cap) {
    ExprStatus expr_status;
    char expr_err[256];
    size_t hash_cap;

    if (!gs) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "GameState pointer is NULL.");
        }
        return false;
    }
    memset(gs, 0, sizeof(*gs));

    if (!case_validate(case_data, err_buf, err_cap)) {
        return false;
    }

    gs->case_data = case_data;
    gs->mode = GAME_MODE_PLAYER;

    hash_cap = compute_hash_capacity_for_case(case_data);
    if (!hash_table_init(&gs->id_table, hash_cap)) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Failed to initialize ID hash table.");
        }
        return false;
    }

    if (!populate_hash_table(gs)) {
        hash_table_free(&gs->id_table);
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Failed to populate ID hash table.");
        }
        return false;
    }

    expr_status = expr_build_from_postfix(case_data->postfix_proof_expr,
                                          &gs->proof_tree,
                                          expr_err, sizeof(expr_err));
    if (expr_status != EXPR_OK) {
        hash_table_free(&gs->id_table);
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Case proof expression error: %s", expr_err);
        }
        return false;
    }

    if (!stack_init(&gs->history_stack, MM_STACK_MAX_CAPACITY)) {
        expr_free(gs->proof_tree);
        gs->proof_tree = NULL;
        hash_table_free(&gs->id_table);
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Failed to initialize history stack.");
        }
        return false;
    }

    if (!init_graph_vertices(gs)) {
        expr_free(gs->proof_tree);
        gs->proof_tree = NULL;
        hash_table_free(&gs->id_table);
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Failed to initialize investigation graph.");
        }
        return false;
    }

    hypothesis_board_init(&gs->hypotheses);
    game_reset(gs);
    if (err_buf && err_cap > 0) {
        snprintf(err_buf, (size_t)err_cap, "OK");
    }
    return true;
}

void game_reset(GameState *gs) {
    int i;
    if (!gs || !gs->case_data) {
        return;
    }
    for (i = 0; i < MM_MAX_EVIDENCE; ++i) {
        gs->evidence_discovered[i] = false;
    }
    for (i = 0; i < MM_MAX_LOCATION_ACTIONS; ++i) {
        gs->action_completed[i] = false;
    }
    for (i = 0; i < MM_MAX_LINKS; ++i) {
        gs->link_accepted[i] = false;
    }
    stack_clear(&gs->history_stack);
    dialogue_state_init(&gs->dialogue, gs->case_data);
    hypothesis_board_free(&gs->hypotheses);
    hypothesis_board_init(&gs->hypotheses);
    stats_init(&gs->stats,
               count_playable_evidence(gs->case_data),
               gs->case_data->suspect_count,
               gs->case_data->contradiction_count);

    memset(&gs->whatif, 0, sizeof(gs->whatif));
    deduction_recompute_candidates(gs->case_data, gs->link_accepted,
                                   &gs->current_candidates);
    gs->solved = false;
    gs->accusation_attempts = 0;
    gs->solved_suspect_index = -1;
    gs->solved_method_index = -1;
    gs->solved_epilogue_index = -1;
    gs->solved_cited_count = 0;
    gs->has_last_hash_trace = false;
    gs->has_last_eval_trace = false;
    gs->has_last_bfs = false;
    gs->has_last_dfs = false;

    (void)game_rebuild_graph(gs);
}

void game_free(GameState *gs) {
    if (!gs) {
        return;
    }
    hypothesis_board_free(&gs->hypotheses);
    graph_free(&gs->graph);
    hash_table_free(&gs->id_table);
    expr_free(gs->proof_tree);
    gs->proof_tree = NULL;
    stack_clear(&gs->history_stack);
    gs->case_data = NULL;
}

void game_set_mode(GameState *gs, GameMode mode) {
    if (!gs) {
        return;
    }
    gs->mode = mode;
}

GameMode game_get_mode(const GameState *gs) {
    if (!gs) {
        return GAME_MODE_PLAYER;
    }
    return gs->mode;
}

bool game_shows_dsa_details(const GameState *gs) {
    if (!gs) {
        return false;
    }
    return gs->mode == GAME_MODE_DSA_LAB;
}

bool game_lookup_id(GameState *gs, const char *id, int *kind_out, int *index_out,
                    HashProbeTrace *trace_out) {
    HashProbeTrace local_trace;
    bool found;

    if (!gs || !id) {
        return false;
    }
    found = hash_table_lookup(&gs->id_table, id, kind_out, index_out, &local_trace);
    gs->has_last_hash_trace = true;
    gs->last_hash_trace = local_trace;
    if (trace_out) {
        *trace_out = local_trace;
    }
    return found;
}

bool game_is_evidence_accessible(const GameState *gs, int ev_index) {
    const Evidence *ev;
    if (!gs || !gs->case_data || ev_index < 0 || ev_index >= gs->case_data->evidence_count) {
        return false;
    }
    ev = &gs->case_data->evidence[ev_index];
    if (ev->is_epilogue && !gs->solved) {
        return false;
    }
    if (ev->requires_unlock) {
        int act_idx = find_location_action_index(gs->case_data, ev->unlock_action_id);
        if (act_idx < 0 || !gs->action_completed[act_idx]) {
            return false;
        }
    }
    return true;
}

bool game_perform_location_action(GameState *gs, const char *action_id,
                                  LocationActionResult *out) {
    int idx;
    if (out) {
        memset(out, 0, sizeof(*out));
        out->action_index = -1;
    }
    if (!gs || !gs->case_data || !action_id) {
        if (out) {
            snprintf(out->message, sizeof(out->message), "Invalid location action.");
        }
        return false;
    }
    if (gs->solved && !gs->whatif.active) {
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "Case is already solved. Solved investigation state is locked.");
        }
        return false;
    }
    idx = find_location_action_index(gs->case_data, action_id);
    if (idx < 0) {
        if (out) {
            snprintf(out->message, sizeof(out->message), "Unknown location action '%s'.", action_id);
        }
        return false;
    }
    if (out) {
        out->success = true;
        out->action_index = idx;
        out->newly_completed = !gs->action_completed[idx];
        snprintf(out->message, sizeof(out->message), "%s",
                 gs->case_data->location_actions[idx].result_text);
    }
    gs->action_completed[idx] = true;
    return true;
}

bool game_inspect_evidence(GameState *gs, const char *ev_id, InspectResult *out) {
    int kind = HASH_KIND_NONE;
    int idx = -1;
    HashProbeTrace trace;
    const Evidence *ev;

    if (out) {
        memset(out, 0, sizeof(*out));
        out->evidence_index = -1;
    }
    if (!gs || !gs->case_data || !ev_id) {
        if (out) {
            snprintf(out->message, sizeof(out->message), "Invalid evidence lookup request.");
        }
        return false;
    }

    if (!game_lookup_id(gs, ev_id, &kind, &idx, &trace) || kind != HASH_KIND_EVIDENCE) {
        if (out) {
            out->hash_trace = trace;
            snprintf(out->message, sizeof(out->message),
                     "Evidence ID '%s' was not found.", ev_id);
        }
        return false;
    }

    ev = &gs->case_data->evidence[idx];
    if (ev->is_epilogue && !gs->solved) {
        if (out) {
            out->hash_trace = trace;
            snprintf(out->message, sizeof(out->message),
                     "That record is sealed until the case is solved.");
        }
        return false;
    }

    if (!game_is_evidence_accessible(gs, idx)) {
        if (out) {
            out->blocked_by_condition = true;
            out->hash_trace = trace;
            snprintf(out->message, sizeof(out->message), "%s",
                     ev->locked_hint
                         ? ev->locked_hint
                         : "That record has not been uncovered yet. Explore its location further.");
        }
        return false;
    }

    if (gs->solved && !gs->whatif.active && !gs->evidence_discovered[idx]) {
        if (out) {
            out->hash_trace = trace;
            snprintf(out->message, sizeof(out->message),
                     "Solved investigation is locked; undiscovered records cannot be added outside What-if Mode.");
        }
        return false;
    }

    if (out) {
        out->success = true;
        out->evidence_index = idx;
        out->newly_discovered = !gs->evidence_discovered[idx];
        out->hash_trace = trace;
        snprintf(out->message, sizeof(out->message),
                 "Inspected [%s] %s.", ev->id, ev->title);
    }
    {
        bool was_discovered = gs->evidence_discovered[idx];
        gs->evidence_discovered[idx] = true;
        if (!game_rebuild_graph(gs)) {
            gs->evidence_discovered[idx] = was_discovered;
            if (out) {
                out->success = false;
                snprintf(out->message, sizeof(out->message),
                         "Failed to update investigation graph.");
            }
            return false;
        }
    }
    if (!gs->whatif.active) {
        sync_stats_counters(gs);
    }
    return true;
}

static bool has_valid_relation(const Case *c, const char *relation) {
    int i;
    if (!c || !relation) {
        return false;
    }
    for (i = 0; i < c->relation_count; ++i) {
        if (strcmp(c->relation_labels[i], relation) == 0) {
            return true;
        }
    }
    return false;
}

bool game_connect_evidence(GameState *gs, const char *ev_a_id, const char *ev_b_id,
                           const char *relation, ConnectResult *out) {
    int kind_a = HASH_KIND_NONE, idx_a = -1;
    int kind_b = HASH_KIND_NONE, idx_b = -1;
    HashProbeTrace trace_a, trace_b;
    int rule_idx;
    HistoryEntry entry;
    StackStatus st;

    if (out) {
        memset(out, 0, sizeof(*out));
        out->rule_index = -1;
    }
    if (!gs || !gs->case_data || !ev_a_id || !ev_b_id || !relation) {
        if (out) {
            snprintf(out->message, sizeof(out->message), "Missing evidence IDs or relation.");
        }
        return false;
    }

    if (gs->solved && !gs->whatif.active) {
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "Case is already solved. Enter What-if Analysis Mode to test changes without altering the solved record.");
        }
        return false;
    }

    if (!game_lookup_id(gs, ev_a_id, &kind_a, &idx_a, &trace_a) || kind_a != HASH_KIND_EVIDENCE) {
        if (out) {
            out->hash_trace_a = trace_a;
            snprintf(out->message, sizeof(out->message), "Unknown evidence ID '%s'.", ev_a_id);
        }
        return false;
    }

    if (!game_lookup_id(gs, ev_b_id, &kind_b, &idx_b, &trace_b) || kind_b != HASH_KIND_EVIDENCE) {
        if (out) {
            out->hash_trace_a = trace_a;
            out->hash_trace_b = trace_b;
            snprintf(out->message, sizeof(out->message), "Unknown evidence ID '%s'.", ev_b_id);
        }
        return false;
    }

    if (out) {
        out->hash_trace_a = trace_a;
        out->hash_trace_b = trace_b;
    }

    if (!gs->evidence_discovered[idx_a]) {
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "Evidence '%s' has not been inspected yet.", ev_a_id);
        }
        return false;
    }
    if (!gs->evidence_discovered[idx_b]) {
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "Evidence '%s' has not been inspected yet.", ev_b_id);
        }
        return false;
    }
    if (idx_a == idx_b) {
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "Cannot connect an evidence card to itself.");
        }
        return false;
    }

    if (!has_valid_relation(gs->case_data, relation)) {
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "Unknown relationship label '%s'.", relation);
        }
        return false;
    }

    rule_idx = deduction_find_matching_rule(gs->case_data, ev_a_id, ev_b_id, relation);
    if (rule_idx < 0) {
        if (!gs->whatif.active) {
            gs->stats.incorrect_connection_attempts++;
        }
        if (out) {
            snprintf(out->message, sizeof(out->message), "%s",
                     deduction_get_mismatch_hint(gs->case_data, ev_a_id, ev_b_id, relation));
        }
        return false;
    }

    if (gs->link_accepted[rule_idx]) {
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "Connection [%s] (%s + %s) is already established on your board.",
                     gs->case_data->link_rules[rule_idx].id,
                     gs->case_data->link_rules[rule_idx].evidence_a_id,
                     gs->case_data->link_rules[rule_idx].evidence_b_id);
        }
        return false;
    }

    memset(&entry, 0, sizeof(entry));
    entry.link_rule_index = rule_idx;
    snprintf(entry.link_id, sizeof(entry.link_id), "%s", gs->case_data->link_rules[rule_idx].id);
    snprintf(entry.evidence_a_id, sizeof(entry.evidence_a_id), "%s", ev_a_id);
    snprintf(entry.evidence_b_id, sizeof(entry.evidence_b_id), "%s", ev_b_id);
    snprintf(entry.relation, sizeof(entry.relation), "%s", relation);

    st = stack_push(&gs->history_stack, entry);
    if (st != STACK_OK) {
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "Cannot record link: %s.", stack_status_string(st));
        }
        return false;
    }

    gs->link_accepted[rule_idx] = true;
    deduction_recompute_candidates(gs->case_data, gs->link_accepted,
                                   &gs->current_candidates);
    if (!game_rebuild_graph(gs)) {
        /* Rollback link on graph allocation failure. */
        (void)stack_pop(&gs->history_stack, NULL);
        gs->link_accepted[rule_idx] = false;
        deduction_recompute_candidates(gs->case_data, gs->link_accepted,
                                       &gs->current_candidates);
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "Failed to update investigation graph (allocation failure).");
        }
        return false;
    }

    if (!gs->whatif.active) {
        sync_stats_counters(gs);
    }

    if (out) {
        out->accepted = true;
        out->rule_index = rule_idx;
        out->link_id = gs->case_data->link_rules[rule_idx].id;
        out->consequence = gs->case_data->link_rules[rule_idx].consequence;
        out->updated_candidates = gs->current_candidates;
        out->proof_currently_satisfied = game_is_proof_satisfied_now(gs, &out->eval_trace);
        snprintf(out->message, sizeof(out->message),
                 "Link [%s] accepted: %s",
                 gs->case_data->link_rules[rule_idx].id,
                 gs->case_data->link_rules[rule_idx].consequence);
    } else {
        game_is_proof_satisfied_now(gs, NULL);
    }

    return true;
}

bool game_undo(GameState *gs, UndoResult *out) {
    HistoryEntry popped;
    StackStatus st;

    if (out) {
        memset(out, 0, sizeof(*out));
    }
    if (!gs || !gs->case_data) {
        if (out) {
            out->stack_status = STACK_ERR_INVALID;
            snprintf(out->message, sizeof(out->message), "Game state is not initialized.");
        }
        return false;
    }

    if (gs->solved && !gs->whatif.active) {
        if (out) {
            out->stack_status = STACK_OK;
            out->updated_candidates = gs->current_candidates;
            snprintf(out->message, sizeof(out->message),
                     "Case is already solved. Enter What-if Analysis Mode to test removing or restoring links.");
        }
        return false;
    }

    st = stack_pop(&gs->history_stack, &popped);
    if (st != STACK_OK) {
        if (out) {
            out->stack_status = st;
            out->updated_candidates = gs->current_candidates;
            snprintf(out->message, sizeof(out->message),
                     "Nothing to undo (%s).", stack_status_string(st));
        }
        return false;
    }

    if (popped.link_rule_index >= 0 &&
        popped.link_rule_index < gs->case_data->link_rule_count) {
        gs->link_accepted[popped.link_rule_index] = false;
    }

    deduction_recompute_candidates(gs->case_data, gs->link_accepted,
                                   &gs->current_candidates);
    if (!game_rebuild_graph(gs)) {
        (void)stack_push(&gs->history_stack, popped);
        if (popped.link_rule_index >= 0 &&
            popped.link_rule_index < gs->case_data->link_rule_count) {
            gs->link_accepted[popped.link_rule_index] = true;
        }
        deduction_recompute_candidates(gs->case_data, gs->link_accepted,
                                       &gs->current_candidates);
        if (out) {
            out->stack_status = STACK_OK;
            out->updated_candidates = gs->current_candidates;
            snprintf(out->message, sizeof(out->message),
                     "Failed to rebuild investigation graph during undo.");
        }
        return false;
    }
    if (!gs->whatif.active) {
        sync_stats_counters(gs);
    }

    if (out) {
        out->success = true;
        out->popped = popped;
        out->stack_status = STACK_OK;
        out->updated_candidates = gs->current_candidates;
        out->proof_currently_satisfied = game_is_proof_satisfied_now(gs, &out->eval_trace);
        snprintf(out->message, sizeof(out->message),
                 "Undid link [%s] (%s + %s: %s). Board and deductions updated.",
                 popped.link_id, popped.evidence_a_id, popped.evidence_b_id, popped.relation);
    } else {
        game_is_proof_satisfied_now(gs, NULL);
    }

    return true;
}

bool game_accuse(GameState *gs, const char *suspect_id, const char *method_id,
                 const char **cited_link_ids, int cited_count, VerdictResult *out) {
    int kind = HASH_KIND_NONE;
    int suspect_idx = -1;
    int method_idx = -1;
    int cited_indices[MM_MAX_LINKS];
    int i;

    if (!out) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    out->epilogue_evidence_index = -1;

    if (!gs || !gs->case_data) {
        out->status = VERDICT_ERR_INVALID_INPUT;
        snprintf(out->message, sizeof(out->message), "Game state is not initialized.");
        return false;
    }

    if (gs->solved && !gs->whatif.active) {
        out->status = VERDICT_SOLVED;
        out->remaining_candidates = gs->current_candidates;
        out->walkthrough = gs->case_data->solved_walkthrough;
        snprintf(out->message, sizeof(out->message),
                 "Case is already solved. Use What-if Analysis or Reset to explore alternatives.");
        return true;
    }

    gs->accusation_attempts++;
    if (!gs->whatif.active) {
        gs->stats.accusation_attempts++;
    }

    if (!suspect_id ||
        !game_lookup_id(gs, suspect_id, &kind, &suspect_idx, NULL) ||
        kind != HASH_KIND_SUSPECT) {
        out->status = VERDICT_ERR_INVALID_INPUT;
        out->remaining_candidates = gs->current_candidates;
        snprintf(out->message, sizeof(out->message),
                 "Unknown suspect ID '%s'.", suspect_id ? suspect_id : "(null)");
        return false;
    }

    if (!method_id ||
        !game_lookup_id(gs, method_id, &kind, &method_idx, NULL) ||
        kind != HASH_KIND_METHOD) {
        out->status = VERDICT_ERR_INVALID_INPUT;
        out->remaining_candidates = gs->current_candidates;
        snprintf(out->message, sizeof(out->message),
                 "Unknown method ID '%s'.", method_id ? method_id : "(null)");
        return false;
    }

    if (cited_count < 0 || cited_count > MM_MAX_LINKS ||
        (cited_count > 0 && !cited_link_ids)) {
        out->status = VERDICT_ERR_INVALID_INPUT;
        out->remaining_candidates = gs->current_candidates;
        snprintf(out->message, sizeof(out->message), "Invalid cited link list.");
        return false;
    }

    for (i = 0; i < cited_count; ++i) {
        int link_idx = -1;
        if (!cited_link_ids[i] ||
            !game_lookup_id(gs, cited_link_ids[i], &kind, &link_idx, NULL) ||
            kind != HASH_KIND_LINK) {
            out->status = VERDICT_ERR_INVALID_INPUT;
            out->remaining_candidates = gs->current_candidates;
            snprintf(out->message, sizeof(out->message),
                     "Unknown link ID '%s'.",
                     cited_link_ids[i] ? cited_link_ids[i] : "(null)");
            return false;
        }
        cited_indices[i] = link_idx;
    }

    deduction_evaluate_verdict(gs->case_data,
                               gs->proof_tree,
                               gs->link_accepted,
                               suspect_idx,
                               method_idx,
                               cited_indices,
                               cited_count,
                               out);

    gs->has_last_eval_trace = true;
    gs->last_eval_trace = out->eval_trace;

    if (out->status == VERDICT_SOLVED && !gs->whatif.active) {
        gs->solved = true;
        gs->solved_suspect_index = suspect_idx;
        gs->solved_method_index = method_idx;
        gs->solved_epilogue_index = out->epilogue_evidence_index;
        gs->solved_cited_count = cited_count;
        for (i = 0; i < cited_count; ++i) {
            gs->solved_cited_links[i] = cited_indices[i];
        }
        if (out->epilogue_evidence_index >= 0 &&
            out->epilogue_evidence_index < gs->case_data->evidence_count) {
            gs->evidence_discovered[out->epilogue_evidence_index] = true;
        }
        sync_stats_counters(gs);
        stats_finalize_solved(&gs->stats);
        (void)game_rebuild_graph(gs);
        return true;
    }

    return out->status == VERDICT_SOLVED;
}

int game_start_interrogation(GameState *gs, const char *suspect_id) {
    int kind = HASH_KIND_NONE;
    int suspect_idx = -1;
    int root_idx;
    bool newly_interviewed = false;

    if (!gs || !gs->case_data || !suspect_id) {
        return -1;
    }
    if (!game_lookup_id(gs, suspect_id, &kind, &suspect_idx, NULL) ||
        kind != HASH_KIND_SUSPECT) {
        return -1;
    }

    root_idx = gs->dialogue.suspect_active_root[suspect_idx];
    if (root_idx < 0) {
        return -1;
    }

    /* Post-solution: allow read-only view of active statement without altering stats/state. */
    if (!gs->solved && !gs->whatif.active) {
        dialogue_visit_node(gs->case_data, &gs->dialogue, suspect_idx, root_idx,
                            &newly_interviewed, NULL);
        sync_stats_counters(gs);
    }
    return root_idx;
}

bool game_interrogate_choose(GameState *gs, int current_node_idx, int choice_index,
                             DialogueStepResult *out) {
    bool ok;
    if (!gs || !gs->case_data) {
        return false;
    }
    if (gs->solved && !gs->whatif.active) {
        if (out) {
            memset(out, 0, sizeof(*out));
            out->next_node_index = -1;
            snprintf(out->message, sizeof(out->message),
                     "Case is already solved. Interrogation log and statistics are locked.");
        }
        return false;
    }
    ok = dialogue_choose(gs->case_data, &gs->dialogue,
                         gs->evidence_discovered, gs->link_accepted,
                         current_node_idx, choice_index, out);
    if (ok && !gs->whatif.active) {
        gs->stats.questions_asked++;
        sync_stats_counters(gs);
    }
    return ok;
}

bool game_interrogate_present_evidence(GameState *gs, const char *suspect_id,
                                       int current_node_idx, const char *ev_id,
                                       ContradictionResult *out) {
    int kind = HASH_KIND_NONE;
    int suspect_idx = -1;
    int ev_idx = -1;
    bool ev_discovered = false;
    bool matched;

    if (out) {
        memset(out, 0, sizeof(*out));
        out->contradiction_index = -1;
        out->unlocked_node_index = -1;
    }
    if (!gs || !gs->case_data || !suspect_id || !ev_id) {
        if (out) {
            snprintf(out->message, sizeof(out->message), "Invalid confrontation input.");
        }
        return false;
    }
    if (gs->solved && !gs->whatif.active) {
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "Case is already solved; solved investigation state is preserved.");
        }
        return false;
    }
    if (!game_lookup_id(gs, suspect_id, &kind, &suspect_idx, NULL) ||
        kind != HASH_KIND_SUSPECT) {
        if (out) {
            snprintf(out->message, sizeof(out->message), "Unknown suspect ID '%s'.", suspect_id);
        }
        return false;
    }
    if (game_lookup_id(gs, ev_id, &kind, &ev_idx, NULL) && kind == HASH_KIND_EVIDENCE) {
        ev_discovered = gs->evidence_discovered[ev_idx];
    }

    matched = dialogue_present_evidence(gs->case_data, &gs->dialogue,
                                        suspect_idx, current_node_idx,
                                        ev_id, ev_discovered, out);
    if (matched && !gs->whatif.active) {
        sync_stats_counters(gs);
    }
    return matched;
}

bool game_check_contradiction(GameState *gs, const char *suspect_id,
                              const char *claim_node_id, const char *ev_id,
                              ContradictionResult *out) {
    int kind = HASH_KIND_NONE;
    int suspect_idx = -1;
    int ev_idx = -1;
    bool ev_discovered = false;
    bool matched;

    if (out) {
        memset(out, 0, sizeof(*out));
        out->contradiction_index = -1;
        out->unlocked_node_index = -1;
    }
    if (!gs || !gs->case_data || !suspect_id || !claim_node_id || !ev_id) {
        if (out) {
            snprintf(out->message, sizeof(out->message), "Missing contradiction check parameters.");
        }
        return false;
    }
    if (gs->solved && !gs->whatif.active) {
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "Case is already solved; solved investigation state is preserved.");
        }
        return false;
    }
    if (!game_lookup_id(gs, suspect_id, &kind, &suspect_idx, NULL) ||
        kind != HASH_KIND_SUSPECT) {
        if (out) {
            snprintf(out->message, sizeof(out->message), "Unknown suspect ID '%s'.", suspect_id);
        }
        return false;
    }
    if (game_lookup_id(gs, ev_id, &kind, &ev_idx, NULL) && kind == HASH_KIND_EVIDENCE) {
        ev_discovered = gs->evidence_discovered[ev_idx];
    }

    matched = dialogue_check_contradiction(gs->case_data, &gs->dialogue,
                                           suspect_idx, claim_node_id,
                                           ev_id, ev_discovered, out);
    if (matched && !gs->whatif.active) {
        sync_stats_counters(gs);
    }
    return matched;
}

bool game_create_hypothesis(GameState *gs, const char *ev_id, const char *suspect_id,
                            const char *note, Hypothesis *out_copy,
                            char *err_buf, size_t err_cap) {
    int kind = HASH_KIND_NONE;
    int ev_idx = -1;
    int susp_idx = -1;

    if (!gs || !gs->case_data || !ev_id || !suspect_id) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, err_cap, "Invalid hypothesis parameters.");
        }
        return false;
    }
    if (gs->solved || gs->whatif.active) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, err_cap,
                     "Hypotheses are locked after solving and during What-if Analysis.");
        }
        return false;
    }
    if (!game_lookup_id(gs, ev_id, &kind, &ev_idx, NULL) ||
        kind != HASH_KIND_EVIDENCE || !gs->evidence_discovered[ev_idx]) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, err_cap, "Evidence '%s' must be discovered before forming a hypothesis.",
                     ev_id);
        }
        return false;
    }
    if (!game_lookup_id(gs, suspect_id, &kind, &susp_idx, NULL) ||
        kind != HASH_KIND_SUSPECT) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, err_cap, "Unknown suspect ID '%s'.", suspect_id);
        }
        return false;
    }

    if (!hypothesis_add(&gs->hypotheses, ev_id, suspect_id, note, out_copy)) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, err_cap, "Failed to allocate hypothesis.");
        }
        return false;
    }

    if (!gs->whatif.active) {
        gs->stats.hypotheses_created++;
    }
    if (err_buf && err_cap > 0) {
        snprintf(err_buf, err_cap, "OK");
    }
    return true;
}

bool game_remove_hypothesis(GameState *gs, int hypothesis_id, char *err_buf, size_t err_cap) {
    if (!gs) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, err_cap, "Game state is NULL.");
        }
        return false;
    }
    if (gs->solved || gs->whatif.active) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, err_cap,
                     "Hypotheses are locked after solving and during What-if Analysis.");
        }
        return false;
    }
    if (!hypothesis_remove(&gs->hypotheses, hypothesis_id)) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, err_cap, "Hypothesis H%02d not found.", hypothesis_id);
        }
        return false;
    }
    if (err_buf && err_cap > 0) {
        snprintf(err_buf, err_cap, "OK");
    }
    return true;
}

bool game_request_hint(GameState *gs, char *hint_buf, size_t hint_cap) {
    int i;
    if (!gs || !gs->case_data || !hint_buf || hint_cap == 0) {
        return false;
    }
    if (gs->solved) {
        snprintf(hint_buf, hint_cap, "The case is already solved.");
        return true;
    }
    for (i = 0; i < gs->case_data->hint_count; ++i) {
        const CaseHint *h = &gs->case_data->hints[i];
        int link_idx = -1;
        int kind = HASH_KIND_NONE;
        if (!h->required_link_id ||
            (game_lookup_id(gs, h->required_link_id, &kind, &link_idx, NULL) &&
             kind == HASH_KIND_LINK && !gs->link_accepted[link_idx])) {
            gs->stats.hints_used++;
            snprintf(hint_buf, hint_cap, "%s", h->text);
            return true;
        }
    }
    gs->stats.hints_used++;
    snprintf(hint_buf, hint_cap,
             "You already have the key connections. Compare who matches every validated rule and choose the physical method.");
    return true;
}

void game_get_report(const GameState *gs, InvestigationReport *report_out) {
    if (!gs || !report_out) {
        return;
    }
    stats_compute_report(&gs->stats, report_out);
}

BFSStatus game_find_shortest_path(GameState *gs, const char *src_id,
                                  const char *dst_id, BFSResult *out) {
    int src_v;
    int dst_v;
    BFSStatus st;

    if (!out) {
        return BFS_ERR_INVALID_VERTEX;
    }
    memset(out, 0, sizeof(*out));
    if (!gs || !src_id || !dst_id) {
        out->status = BFS_ERR_INVALID_VERTEX;
        return out->status;
    }

    src_v = graph_find_vertex(&gs->graph, src_id);
    dst_v = graph_find_vertex(&gs->graph, dst_id);
    st = bfs_shortest_path(&gs->graph, src_v, dst_v, out);
    gs->has_last_bfs = true;
    gs->last_bfs = *out;
    return st;
}

DFSStatus game_dfs_from(GameState *gs, const char *start_id, DFSTrace *out) {
    int start_v;
    DFSStatus st;

    if (!out) {
        return DFS_ERR_INVALID_VERTEX;
    }
    memset(out, 0, sizeof(*out));
    if (!gs || !start_id) {
        out->status = DFS_ERR_INVALID_VERTEX;
        return out->status;
    }

    start_v = graph_find_vertex(&gs->graph, start_id);
    st = dfs_traverse_from(&gs->graph, start_v, out);
    gs->has_last_dfs = true;
    gs->last_dfs = *out;
    return st;
}

bool game_find_components(GameState *gs, DFSComponentsResult *out) {
    if (!gs || !out) {
        return false;
    }
    if (!dfs_find_components(&gs->graph, out)) {
        return false;
    }
    gs->has_last_dfs = true;
    gs->last_dfs = out->trace;
    return true;
}

bool game_enter_whatif(GameState *gs, char *msg_buf, size_t msg_cap) {
    int i;
    if (!gs || !gs->case_data) {
        if (msg_buf && msg_cap > 0) {
            snprintf(msg_buf, msg_cap, "Game state is not initialized.");
        }
        return false;
    }
    if (!gs->solved) {
        if (msg_buf && msg_cap > 0) {
            snprintf(msg_buf, msg_cap, "What-if Analysis unlocks only after solving the case.");
        }
        return false;
    }
    if (gs->whatif.active) {
        if (msg_buf && msg_cap > 0) {
            snprintf(msg_buf, msg_cap, "Already inside What-if Analysis Mode.");
        }
        return false;
    }

    for (i = 0; i < MM_MAX_LINKS; ++i) {
        gs->whatif.snapshot.link_accepted[i] = gs->link_accepted[i];
    }
    for (i = 0; i < MM_MAX_EVIDENCE; ++i) {
        gs->whatif.snapshot.evidence_discovered[i] = gs->evidence_discovered[i];
    }
    for (i = 0; i < MM_MAX_LOCATION_ACTIONS; ++i) {
        gs->whatif.snapshot.action_completed[i] = gs->action_completed[i];
    }
    gs->whatif.snapshot.history_stack = gs->history_stack;
    gs->whatif.snapshot.dialogue = gs->dialogue;
    gs->whatif.snapshot.stats = gs->stats;
    gs->whatif.active = true;

    if (msg_buf && msg_cap > 0) {
        snprintf(msg_buf, msg_cap,
                 "Entered What-if Analysis Mode. Original solved state is preserved.");
    }
    return true;
}

static bool resolve_whatif_link(GameState *gs, const char *link_id, int *rule_idx_out) {
    int kind = HASH_KIND_NONE;
    int idx = -1;
    if (!gs || !link_id) {
        return false;
    }
    if (!game_lookup_id(gs, link_id, &kind, &idx, NULL) || kind != HASH_KIND_LINK) {
        return false;
    }
    *rule_idx_out = idx;
    return true;
}

bool game_whatif_remove_link(GameState *gs, const char *link_id, WhatIfLinkResult *out) {
    int idx = -1;
    if (out) {
        memset(out, 0, sizeof(*out));
        out->rule_index = -1;
    }
    if (!gs || !gs->case_data || !gs->whatif.active) {
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "What-if Analysis Mode is not active.");
        }
        return false;
    }
    if (!resolve_whatif_link(gs, link_id, &idx)) {
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "Unknown link ID '%s'.", link_id ? link_id : "(null)");
        }
        return false;
    }
    if (!gs->link_accepted[idx]) {
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "Link [%s] is already inactive in What-if Analysis.",
                     gs->case_data->link_rules[idx].id);
        }
        return false;
    }

    gs->link_accepted[idx] = false;
    deduction_recompute_candidates(gs->case_data, gs->link_accepted,
                                   &gs->current_candidates);
    if (!game_rebuild_graph(gs)) {
        gs->link_accepted[idx] = true;
        deduction_recompute_candidates(gs->case_data, gs->link_accepted,
                                       &gs->current_candidates);
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "Failed to rebuild graph during What-if removal.");
        }
        return false;
    }

    if (out) {
        out->success = true;
        out->rule_index = idx;
        out->link_id = gs->case_data->link_rules[idx].id;
        out->updated_candidates = gs->current_candidates;
        out->proof_currently_satisfied = game_is_proof_satisfied_now(gs, &out->eval_trace);
        snprintf(out->message, sizeof(out->message),
                 "What-if: temporarily removed link [%s].", out->link_id);
    }
    return true;
}

bool game_whatif_restore_link(GameState *gs, const char *link_id, WhatIfLinkResult *out) {
    int idx = -1;
    const LinkRule *rule;
    int kind_a = 0, idx_a = -1, kind_b = 0, idx_b = -1;

    if (out) {
        memset(out, 0, sizeof(*out));
        out->rule_index = -1;
    }
    if (!gs || !gs->case_data || !gs->whatif.active) {
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "What-if Analysis Mode is not active.");
        }
        return false;
    }
    if (!resolve_whatif_link(gs, link_id, &idx)) {
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "Unknown link ID '%s'.", link_id ? link_id : "(null)");
        }
        return false;
    }
    if (gs->link_accepted[idx]) {
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "Link [%s] is already active.", gs->case_data->link_rules[idx].id);
        }
        return false;
    }

    rule = &gs->case_data->link_rules[idx];
    if (!gs->whatif.snapshot.link_accepted[idx]) {
        bool has_a = game_lookup_id(gs, rule->evidence_a_id, &kind_a, &idx_a, NULL) &&
                     kind_a == HASH_KIND_EVIDENCE && gs->evidence_discovered[idx_a];
        bool has_b = game_lookup_id(gs, rule->evidence_b_id, &kind_b, &idx_b, NULL) &&
                     kind_b == HASH_KIND_EVIDENCE && gs->evidence_discovered[idx_b];
        if (!has_a || !has_b) {
            if (out) {
                snprintf(out->message, sizeof(out->message),
                         "Link [%s] cannot be enabled because its evidence cards were not discovered.",
                         rule->id);
            }
            return false;
        }
    }

    gs->link_accepted[idx] = true;
    deduction_recompute_candidates(gs->case_data, gs->link_accepted,
                                   &gs->current_candidates);
    if (!game_rebuild_graph(gs)) {
        gs->link_accepted[idx] = false;
        deduction_recompute_candidates(gs->case_data, gs->link_accepted,
                                       &gs->current_candidates);
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "Failed to rebuild graph during What-if restore.");
        }
        return false;
    }

    if (out) {
        out->success = true;
        out->rule_index = idx;
        out->link_id = rule->id;
        out->updated_candidates = gs->current_candidates;
        out->proof_currently_satisfied = game_is_proof_satisfied_now(gs, &out->eval_trace);
        snprintf(out->message, sizeof(out->message),
                 "What-if: restored/enabled link [%s].", rule->id);
    }
    return true;
}

bool game_exit_whatif(GameState *gs, char *msg_buf, size_t msg_cap) {
    int i;
    if (!gs || !gs->case_data || !gs->whatif.active) {
        if (msg_buf && msg_cap > 0) {
            snprintf(msg_buf, msg_cap, "What-if Analysis Mode is not active.");
        }
        return false;
    }

    for (i = 0; i < MM_MAX_LINKS; ++i) {
        gs->link_accepted[i] = gs->whatif.snapshot.link_accepted[i];
    }
    for (i = 0; i < MM_MAX_EVIDENCE; ++i) {
        gs->evidence_discovered[i] = gs->whatif.snapshot.evidence_discovered[i];
    }
    for (i = 0; i < MM_MAX_LOCATION_ACTIONS; ++i) {
        gs->action_completed[i] = gs->whatif.snapshot.action_completed[i];
    }
    gs->history_stack = gs->whatif.snapshot.history_stack;
    gs->dialogue = gs->whatif.snapshot.dialogue;
    gs->stats = gs->whatif.snapshot.stats;
    gs->whatif.active = false;

    deduction_recompute_candidates(gs->case_data, gs->link_accepted,
                                   &gs->current_candidates);
    (void)game_rebuild_graph(gs);
    (void)game_is_proof_satisfied_now(gs, NULL);

    if (msg_buf && msg_cap > 0) {
        snprintf(msg_buf, msg_cap,
                 "Exited What-if Analysis. Original solved investigation restored.");
    }
    return true;
}

bool game_is_proof_satisfied_now(GameState *gs, ExprEvalTrace *trace_out) {
    ExprEvalTrace local_trace;
    bool res;

    if (!gs || !gs->proof_tree) {
        return false;
    }
    res = expr_evaluate_postorder(gs->proof_tree, lookup_game_accepted_link,
                                  gs, &local_trace);
    gs->has_last_eval_trace = true;
    gs->last_eval_trace = local_trace;
    if (trace_out) {
        *trace_out = local_trace;
    }
    return res;
}

int game_count_discovered_evidence(const GameState *gs) {
    int i;
    int count = 0;
    if (!gs || !gs->case_data) {
        return 0;
    }
    for (i = 0; i < gs->case_data->evidence_count; ++i) {
        if (gs->evidence_discovered[i]) {
            count++;
        }
    }
    return count;
}

int game_count_accepted_links(const GameState *gs) {
    int i;
    int count = 0;
    if (!gs || !gs->case_data) {
        return 0;
    }
    for (i = 0; i < gs->case_data->link_rule_count; ++i) {
        if (gs->link_accepted[i]) {
            count++;
        }
    }
    return count;
}
