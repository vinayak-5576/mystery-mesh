#include "json_response.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char *json_resp_ok_string(cJSON *data) {
    cJSON *root = cJSON_CreateObject();
    char *out;
    if (!root) {
        cJSON_Delete(data);
        return NULL;
    }
    cJSON_AddBoolToObject(root, "ok", 1);
    if (data) {
        cJSON_AddItemToObject(root, "data", data);
    } else {
        cJSON_AddObjectToObject(root, "data");
    }
    out = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    return out;
}

char *json_resp_error_string(const char *code, const char *message) {
    cJSON *root = cJSON_CreateObject();
    cJSON *err = cJSON_CreateObject();
    char *out;
    if (!root || !err) {
        cJSON_Delete(root);
        cJSON_Delete(err);
        return NULL;
    }
    cJSON_AddBoolToObject(root, "ok", 0);
    cJSON_AddStringToObject(err, "code", code ? code : "ERROR");
    cJSON_AddStringToObject(err, "message", message ? message : "Request failed.");
    cJSON_AddItemToObject(root, "error", err);
    out = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    return out;
}

static cJSON *build_candidate_array(const Case *c, const SuspectSet *set) {
    cJSON *arr = cJSON_CreateArray();
    int i;
    for (i = 0; i < c->suspect_count; ++i) {
        if (suspect_set_contains(set, i)) {
            cJSON *item = cJSON_CreateObject();
            cJSON_AddStringToObject(item, "id", c->suspects[i].id);
            cJSON_AddStringToObject(item, "name", c->suspects[i].name);
            cJSON_AddItemToArray(arr, item);
        }
    }
    return arr;
}

static cJSON *build_eval_trace_json(const ExprEvalTrace *et) {
    cJSON *obj = cJSON_CreateObject();
    cJSON *steps = cJSON_CreateArray();
    int i;
    cJSON_AddBoolToObject(obj, "final_result", et->final_result ? 1 : 0);
    for (i = 0; i < et->step_count; ++i) {
        cJSON *s = cJSON_CreateObject();
        const char *type_str = "OPERAND";
        if (et->steps[i].type == EXPR_NODE_AND) {
            type_str = "AND";
        } else if (et->steps[i].type == EXPR_NODE_OR) {
            type_str = "OR";
        }
        cJSON_AddStringToObject(s, "token", et->steps[i].token);
        cJSON_AddStringToObject(s, "node_path", et->steps[i].node_path);
        cJSON_AddStringToObject(s, "type", type_str);
        cJSON_AddBoolToObject(s, "value", et->steps[i].value ? 1 : 0);
        cJSON_AddItemToArray(steps, s);
    }
    cJSON_AddItemToObject(obj, "steps", steps);
    return obj;
}

cJSON *json_build_state(const GameState *gs) {
    const Case *c = gs->case_data;
    cJSON *obj = cJSON_CreateObject();
    cJSON *counts = cJSON_CreateObject();
    cJSON *rels = cJSON_CreateArray();
    cJSON *methods = cJSON_CreateArray();
    bool show_dsa = game_shows_dsa_details(gs);
    int i;
    int actions_done = 0;

    for (i = 0; i < c->location_action_count; ++i) {
        if (gs->action_completed[i]) {
            actions_done++;
        }
    }

    cJSON_AddStringToObject(obj, "case_id", c->id);
    cJSON_AddStringToObject(obj, "title", c->title);
    cJSON_AddStringToObject(obj, "briefing", c->briefing);
    cJSON_AddStringToObject(obj, "rules_text", c->rules_text);
    cJSON_AddStringToObject(obj, "glossary_text", c->glossary_text);
    cJSON_AddStringToObject(obj, "mode", show_dsa ? "dsa_lab" : "player");
    cJSON_AddBoolToObject(obj, "solved", gs->solved ? 1 : 0);
    cJSON_AddBoolToObject(obj, "whatif_active", gs->whatif.active ? 1 : 0);

    cJSON_AddNumberToObject(counts, "evidence_discovered", gs->stats.evidence_discovered);
    cJSON_AddNumberToObject(counts, "playable_evidence_total", gs->stats.playable_evidence_total);
    cJSON_AddNumberToObject(counts, "actions_completed", actions_done);
    cJSON_AddNumberToObject(counts, "connections", game_count_accepted_links(gs));
    cJSON_AddNumberToObject(counts, "suspects_interviewed", gs->stats.suspects_interviewed);
    cJSON_AddNumberToObject(counts, "total_suspects", gs->stats.total_suspects);
    cJSON_AddNumberToObject(counts, "contradictions_identified", gs->stats.contradictions_identified);
    cJSON_AddNumberToObject(counts, "total_contradictions", gs->stats.total_contradictions);
    cJSON_AddNumberToObject(counts, "hypotheses", hypothesis_count(&gs->hypotheses));
    cJSON_AddItemToObject(obj, "counts", counts);

    for (i = 0; i < c->relation_count; ++i) {
        cJSON_AddItemToArray(rels, cJSON_CreateString(c->relation_labels[i]));
    }
    cJSON_AddItemToObject(obj, "relation_labels", rels);

    /* Never include is_correct in methods! */
    for (i = 0; i < c->method_count; ++i) {
        cJSON *m = cJSON_CreateObject();
        cJSON_AddStringToObject(m, "id", c->methods[i].id);
        cJSON_AddStringToObject(m, "name", c->methods[i].name);
        cJSON_AddStringToObject(m, "description", c->methods[i].description);
        cJSON_AddItemToArray(methods, m);
    }
    cJSON_AddItemToObject(obj, "methods", methods);

    if (show_dsa || gs->whatif.active) {
        cJSON_AddNumberToObject(obj, "candidate_count", gs->current_candidates.count);
        cJSON_AddItemToObject(obj, "candidates", build_candidate_array(c, &gs->current_candidates));
    }

    return obj;
}

cJSON *json_build_locations(const GameState *gs) {
    const Case *c = gs->case_data;
    cJSON *arr = cJSON_CreateArray();
    int i, j;

    for (i = 0; i < c->location_count; ++i) {
        cJSON *loc = cJSON_CreateObject();
        cJSON *cards = cJSON_CreateArray();
        cJSON *actions = cJSON_CreateArray();

        cJSON_AddStringToObject(loc, "id", c->locations[i].id);
        cJSON_AddStringToObject(loc, "name", c->locations[i].name);
        cJSON_AddStringToObject(loc, "description", c->locations[i].description);

        /* Return only accessible evidence stubs (NEVER unseen text). */
        for (j = 0; j < c->evidence_count; ++j) {
            if (c->evidence[j].location_index == i && game_is_evidence_accessible(gs, j)) {
                cJSON *card = cJSON_CreateObject();
                cJSON_AddStringToObject(card, "id", c->evidence[j].id);
                cJSON_AddStringToObject(card, "title", c->evidence[j].title);
                cJSON_AddBoolToObject(card, "collected", gs->evidence_discovered[j] ? 1 : 0);
                cJSON_AddBoolToObject(card, "is_epilogue", c->evidence[j].is_epilogue ? 1 : 0);
                cJSON_AddItemToArray(cards, card);
            }
        }
        cJSON_AddItemToObject(loc, "evidence", cards);

        for (j = 0; j < c->location_action_count; ++j) {
            if (c->location_actions[j].location_index == i) {
                cJSON *act = cJSON_CreateObject();
                cJSON_AddStringToObject(act, "id", c->location_actions[j].id);
                cJSON_AddStringToObject(act, "label", c->location_actions[j].label);
                cJSON_AddBoolToObject(act, "completed", gs->action_completed[j] ? 1 : 0);
                cJSON_AddItemToArray(actions, act);
            }
        }
        cJSON_AddItemToObject(loc, "actions", actions);
        cJSON_AddItemToArray(arr, loc);
    }

    return arr;
}

cJSON *json_build_suspects(const GameState *gs) {
    const Case *c = gs->case_data;
    cJSON *arr = cJSON_CreateArray();
    bool show_dsa = game_shows_dsa_details(gs);
    int i;

    for (i = 0; i < c->suspect_count; ++i) {
        const Suspect *s = &c->suspects[i];
        cJSON *item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "id", s->id);
        cJSON_AddStringToObject(item, "name", s->name);
        cJSON_AddStringToObject(item, "role", s->role);
        cJSON_AddStringToObject(item, "statement", s->statement);
        if (s->background) {
            cJSON_AddStringToObject(item, "background", s->background);
        }
        if (s->alibi_summary && gs->dialogue.suspect_interviewed[i]) {
            cJSON_AddStringToObject(item, "alibi_summary", s->alibi_summary);
        }
        cJSON_AddBoolToObject(item, "interviewed", gs->dialogue.suspect_interviewed[i] ? 1 : 0);
        cJSON_AddBoolToObject(item, "confronted", gs->dialogue.suspect_confronted[i] ? 1 : 0);
        if (show_dsa) {
            cJSON_AddBoolToObject(item, "consistent",
                                  suspect_set_contains(&gs->current_candidates, i) ? 1 : 0);
        }
        cJSON_AddItemToArray(arr, item);
    }
    return arr;
}

cJSON *json_build_collected_evidence(const GameState *gs) {
    const Case *c = gs->case_data;
    cJSON *arr = cJSON_CreateArray();
    int i;

    for (i = 0; i < c->evidence_count; ++i) {
        if (gs->evidence_discovered[i]) {
            const Evidence *ev = &c->evidence[i];
            cJSON *item = cJSON_CreateObject();
            cJSON_AddStringToObject(item, "id", ev->id);
            cJSON_AddStringToObject(item, "title", ev->title);
            cJSON_AddStringToObject(item, "location_id", c->locations[ev->location_index].id);
            cJSON_AddStringToObject(item, "location_name", c->locations[ev->location_index].name);
            cJSON_AddStringToObject(item, "text", ev->text);
            cJSON_AddBoolToObject(item, "is_epilogue", ev->is_epilogue ? 1 : 0);
            cJSON_AddItemToArray(arr, item);
        }
    }
    return arr;
}

cJSON *json_build_dialogue_node(const GameState *gs, int node_idx) {
    const Case *c = gs->case_data;
    const DialogueNode *dn = &c->dialogue_nodes[node_idx];
    cJSON *obj = cJSON_CreateObject();
    cJSON *choices = cJSON_CreateArray();
    int i;

    cJSON_AddStringToObject(obj, "node_id", dn->id);
    cJSON_AddStringToObject(obj, "suspect_id", dn->suspect_id);
    cJSON_AddStringToObject(obj, "speaker_line", dn->speaker_line);
    if (dn->finding_note) {
        cJSON_AddStringToObject(obj, "finding_note", dn->finding_note);
    } else {
        cJSON_AddNullToObject(obj, "finding_note");
    }
    cJSON_AddBoolToObject(obj, "is_confrontation_node", dn->is_confrontation_node ? 1 : 0);

    for (i = 0; i < dn->choice_count; ++i) {
        const DialogueChoice *ch = &dn->choices[i];
        bool unlocked = dialogue_is_choice_unlocked(
            c, &gs->dialogue, gs->evidence_discovered, gs->link_accepted, ch);
        cJSON *ch_obj = cJSON_CreateObject();
        cJSON_AddNumberToObject(ch_obj, "choice_index", i);
        cJSON_AddStringToObject(ch_obj, "label", ch->label);
        cJSON_AddBoolToObject(ch_obj, "unlocked", unlocked ? 1 : 0);
        if (!unlocked && ch->locked_hint) {
            cJSON_AddStringToObject(ch_obj, "locked_hint", ch->locked_hint);
        } else {
            cJSON_AddNullToObject(ch_obj, "locked_hint");
        }
        cJSON_AddItemToArray(choices, ch_obj);
    }
    cJSON_AddItemToObject(obj, "choices", choices);
    return obj;
}

cJSON *json_build_contradictions(const GameState *gs) {
    const Case *c = gs->case_data;
    cJSON *obj = cJSON_CreateObject();
    cJSON *confirmed = cJSON_CreateArray();
    cJSON *claims = cJSON_CreateArray();
    int i;

    for (i = 0; i < c->contradiction_count; ++i) {
        if (gs->dialogue.contradiction_found[i]) {
            const ContradictionRule *cr = &c->contradictions[i];
            cJSON *item = cJSON_CreateObject();
            cJSON_AddStringToObject(item, "id", cr->id);
            cJSON_AddStringToObject(item, "suspect_id", cr->suspect_id);
            cJSON_AddStringToObject(item, "claim_node_id", cr->claim_node_id);
            cJSON_AddStringToObject(item, "claim_summary", cr->claim_summary);
            cJSON_AddStringToObject(item, "evidence_id", cr->evidence_id);
            cJSON_AddStringToObject(item, "finding_text", cr->finding_text);
            cJSON_AddItemToArray(confirmed, item);
        }
    }

    /* Include visited suspect statement notes so UI can compare statements vs evidence. */
    for (i = 0; i < c->dialogue_node_count; ++i) {
        const DialogueNode *dn = &c->dialogue_nodes[i];
        if (gs->dialogue.node_visited[i] && dn->finding_note) {
            cJSON *cl = cJSON_CreateObject();
            cJSON_AddStringToObject(cl, "node_id", dn->id);
            cJSON_AddStringToObject(cl, "suspect_id", dn->suspect_id);
            cJSON_AddStringToObject(cl, "note", dn->finding_note);
            cJSON_AddBoolToObject(cl, "is_confrontation_node", dn->is_confrontation_node ? 1 : 0);
            cJSON_AddItemToArray(claims, cl);
        }
    }

    cJSON_AddNumberToObject(obj, "confirmed_count", gs->stats.contradictions_identified);
    cJSON_AddNumberToObject(obj, "total_count", c->contradiction_count);
    cJSON_AddItemToObject(obj, "confirmed", confirmed);
    cJSON_AddItemToObject(obj, "recorded_statements", claims);
    return obj;
}

cJSON *json_build_connections(const GameState *gs) {
    const Case *c = gs->case_data;
    cJSON *obj = cJSON_CreateObject();
    cJSON *validated = cJSON_CreateArray();
    cJSON *misleading = cJSON_CreateArray();
    int i;

    for (i = 0; i < c->link_rule_count; ++i) {
        if (gs->link_accepted[i]) {
            const LinkRule *r = &c->link_rules[i];
            cJSON *item = cJSON_CreateObject();
            cJSON_AddStringToObject(item, "id", r->id);
            cJSON_AddStringToObject(item, "evidence_a_id", r->evidence_a_id);
            cJSON_AddStringToObject(item, "evidence_b_id", r->evidence_b_id);
            cJSON_AddStringToObject(item, "relation", r->relation_label);
            cJSON_AddStringToObject(item, "consequence", r->consequence);
            cJSON_AddBoolToObject(item, "constrains_suspects", r->constrains_suspects ? 1 : 0);
            if (r->constrains_suspects) {
                cJSON_AddItemToArray(validated, item);
            } else {
                cJSON_AddItemToArray(misleading, item);
            }
        }
    }

    cJSON_AddItemToObject(obj, "validated_links", validated);
    cJSON_AddItemToObject(obj, "explained_misleading", misleading);
    return obj;
}

cJSON *json_build_hypotheses(const GameState *gs) {
    cJSON *arr = cJSON_CreateArray();
    const Hypothesis *cur = gs->hypotheses.head;
    while (cur != NULL) {
        cJSON *item = cJSON_CreateObject();
        cJSON_AddNumberToObject(item, "id", cur->id);
        cJSON_AddStringToObject(item, "evidence_id", cur->evidence_id);
        cJSON_AddStringToObject(item, "suspect_id", cur->suspect_id);
        cJSON_AddStringToObject(item, "note", cur->note);
        cJSON_AddBoolToObject(item, "verified", 0);
        cJSON_AddItemToArray(arr, item);
        cur = cur->next;
    }
    return arr;
}

cJSON *json_build_graph(const GameState *gs, bool include_indices) {
    const Graph *g = &gs->graph;
    cJSON *obj = cJSON_CreateObject();
    cJSON *nodes = cJSON_CreateArray();
    cJSON *edges = cJSON_CreateArray();
    int u;

    for (u = 0; u < g->vertex_count; ++u) {
        const GraphVertex *v = &g->vertices[u];
        const GraphAdjNode *adj;
        if (!v->visible) {
            continue;
        }
        {
            cJSON *node = cJSON_CreateObject();
            cJSON_AddStringToObject(node, "id", v->id);
            cJSON_AddStringToObject(node, "name", v->name);
            cJSON_AddStringToObject(node, "type", graph_vertex_type_name(v->type));
            if (include_indices) {
                cJSON_AddNumberToObject(node, "vertex_index", v->index);
            }
            cJSON_AddItemToArray(nodes, node);
        }

        adj = g->adj_lists[u];
        while (adj != NULL) {
            int dst = adj->dest_vertex;
            if (dst > u && g->vertices[dst].visible) {
                cJSON *edge = cJSON_CreateObject();
                cJSON_AddStringToObject(edge, "from", v->id);
                cJSON_AddStringToObject(edge, "to", g->vertices[dst].id);
                cJSON_AddStringToObject(edge, "label", adj->label);
                cJSON_AddItemToArray(edges, edge);
            }
            adj = adj->next;
        }
    }

    cJSON_AddNumberToObject(obj, "visible_vertex_count", graph_visible_vertex_count(g));
    cJSON_AddNumberToObject(obj, "edge_count", g->edge_count);
    cJSON_AddItemToObject(obj, "nodes", nodes);
    cJSON_AddItemToObject(obj, "edges", edges);
    return obj;
}

cJSON *json_build_bfs_result(const GameState *gs, const BFSResult *res) {
    const Graph *g = &gs->graph;
    cJSON *obj = cJSON_CreateObject();
    cJSON *path = cJSON_CreateArray();
    cJSON *edge_labels = cJSON_CreateArray();
    cJSON *visit_order = cJSON_CreateArray();
    cJSON *steps = cJSON_CreateArray();
    cJSON *final_visited = cJSON_CreateArray();
    cJSON *final_parents = cJSON_CreateObject();
    int i, j;

    cJSON_AddStringToObject(obj, "status", bfs_status_string(res->status));
    cJSON_AddBoolToObject(obj, "found", res->found ? 1 : 0);
    cJSON_AddNumberToObject(obj, "path_length", res->path_length);
    cJSON_AddNumberToObject(obj, "edge_count", res->edge_count);
    cJSON_AddNumberToObject(obj, "queue_capacity", res->queue_capacity);

    for (i = 0; i < res->path_length; ++i) {
        cJSON_AddItemToArray(path, cJSON_CreateString(g->vertices[res->path_vertices[i]].id));
    }
    for (i = 0; i < res->edge_count; ++i) {
        cJSON_AddItemToArray(edge_labels, cJSON_CreateString(res->path_edge_labels[i]));
    }
    for (i = 0; i < res->visit_count; ++i) {
        cJSON_AddItemToArray(visit_order, cJSON_CreateString(g->vertices[res->visit_order[i]].id));
    }
    for (i = 0; i < g->vertex_count; ++i) {
        if (res->visited[i]) {
            cJSON_AddItemToArray(final_visited, cJSON_CreateString(g->vertices[i].id));
        }
        if (res->parent[i] >= 0 && res->parent[i] < g->vertex_count) {
            cJSON_AddStringToObject(final_parents, g->vertices[i].id,
                                    g->vertices[res->parent[i]].id);
        }
    }

    for (i = 0; i < res->step_count; ++i) {
        const BFSStep *st = &res->steps[i];
        cJSON *s = cJSON_CreateObject();
        cJSON *q_arr = cJSON_CreateArray();
        cJSON *slots_arr = cJSON_CreateArray();
        cJSON *vis_arr = cJSON_CreateArray();
        cJSON *par_obj = cJSON_CreateObject();

        cJSON_AddStringToObject(s, "event",
                                st->type == BFS_EVENT_ENQUEUE ? "ENQUEUE" : "DEQUEUE");
        cJSON_AddStringToObject(s, "vertex", g->vertices[st->vertex].id);
        if (st->parent_vertex >= 0) {
            cJSON_AddStringToObject(s, "parent", g->vertices[st->parent_vertex].id);
        } else {
            cJSON_AddNullToObject(s, "parent");
        }
        cJSON_AddNumberToObject(s, "queue_front", st->queue_front);
        cJSON_AddNumberToObject(s, "queue_rear", st->queue_rear);
        cJSON_AddNumberToObject(s, "queue_size", st->queue_size);
        for (j = 0; j < st->queue_size; ++j) {
            cJSON_AddItemToArray(q_arr, cJSON_CreateString(g->vertices[st->queue_items[j]].id));
        }
        for (j = 0; j < res->queue_capacity; ++j) {
            int sv = st->queue_slots[j];
            if (sv >= 0 && sv < g->vertex_count) {
                cJSON_AddItemToArray(slots_arr, cJSON_CreateString(g->vertices[sv].id));
            } else {
                cJSON_AddItemToArray(slots_arr, cJSON_CreateNull());
            }
        }
        for (j = 0; j < g->vertex_count; ++j) {
            if (st->visited_snapshot[j]) {
                cJSON_AddItemToArray(vis_arr, cJSON_CreateString(g->vertices[j].id));
            }
            if (st->parent_snapshot[j] >= 0 && st->parent_snapshot[j] < g->vertex_count) {
                cJSON_AddStringToObject(par_obj, g->vertices[j].id,
                                        g->vertices[st->parent_snapshot[j]].id);
            }
        }
        cJSON_AddItemToObject(s, "queue", q_arr);
        cJSON_AddItemToObject(s, "queue_slots", slots_arr);
        cJSON_AddItemToObject(s, "visited", vis_arr);
        cJSON_AddItemToObject(s, "parents", par_obj);
        cJSON_AddItemToArray(steps, s);
    }

    cJSON_AddItemToObject(obj, "path", path);
    cJSON_AddItemToObject(obj, "path_edge_labels", edge_labels);
    cJSON_AddItemToObject(obj, "visit_order", visit_order);
    cJSON_AddItemToObject(obj, "visited", final_visited);
    cJSON_AddItemToObject(obj, "parents", final_parents);
    cJSON_AddItemToObject(obj, "steps", steps);
    return obj;
}

cJSON *json_build_dfs_trace(const GameState *gs, const DFSTrace *tr) {
    const Graph *g = &gs->graph;
    cJSON *obj = cJSON_CreateObject();
    cJSON *visit_order = cJSON_CreateArray();
    cJSON *events = cJSON_CreateArray();
    int i;

    cJSON_AddNumberToObject(obj, "max_depth", tr->max_depth);
    for (i = 0; i < tr->visit_count; ++i) {
        cJSON_AddItemToArray(visit_order, cJSON_CreateString(g->vertices[tr->visit_order[i]].id));
    }
    for (i = 0; i < tr->event_count; ++i) {
        const DFSEvent *ev = &tr->events[i];
        cJSON *e = cJSON_CreateObject();
        cJSON_AddStringToObject(e, "event", dfs_event_type_name(ev->type));
        cJSON_AddStringToObject(e, "vertex", g->vertices[ev->vertex].id);
        if (ev->parent_vertex >= 0) {
            cJSON_AddStringToObject(e, "parent", g->vertices[ev->parent_vertex].id);
        } else {
            cJSON_AddNullToObject(e, "parent");
        }
        cJSON_AddNumberToObject(e, "depth", ev->depth);
        cJSON_AddNumberToObject(e, "component_id", ev->component_id + 1);
        cJSON_AddItemToArray(events, e);
    }

    cJSON_AddItemToObject(obj, "visit_order", visit_order);
    cJSON_AddItemToObject(obj, "events", events);
    return obj;
}

cJSON *json_build_dfs_components(const GameState *gs, const DFSComponentsResult *res) {
    const Graph *g = &gs->graph;
    cJSON *obj = cJSON_CreateObject();
    cJSON *comps = cJSON_CreateArray();
    int i, j;

    cJSON_AddNumberToObject(obj, "component_count", res->component_count);
    cJSON_AddNumberToObject(obj, "isolated_count", res->isolated_count);

    for (i = 0; i < res->component_count; ++i) {
        const DFSComponent *comp = &res->components[i];
        cJSON *c_obj = cJSON_CreateObject();
        cJSON *verts = cJSON_CreateArray();
        cJSON_AddNumberToObject(c_obj, "component_id", comp->component_id + 1);
        cJSON_AddNumberToObject(c_obj, "size", comp->size);
        cJSON_AddBoolToObject(c_obj, "is_isolated", comp->is_isolated ? 1 : 0);
        for (j = 0; j < comp->size; ++j) {
            cJSON_AddItemToArray(verts, cJSON_CreateString(g->vertices[comp->vertices[j]].id));
        }
        cJSON_AddItemToObject(c_obj, "vertices", verts);
        cJSON_AddItemToArray(comps, c_obj);
    }

    cJSON_AddItemToObject(obj, "components", comps);
    cJSON_AddItemToObject(obj, "trace", json_build_dfs_trace(gs, &res->trace));
    return obj;
}

cJSON *json_build_hash_trace(const HashProbeTrace *t) {
    cJSON *obj = cJSON_CreateObject();
    cJSON *seq = cJSON_CreateArray();
    size_t i;

    cJSON_AddStringToObject(obj, "key", t->key);
    cJSON_AddNumberToObject(obj, "capacity", (double)t->capacity);
    cJSON_AddNumberToObject(obj, "h1", (double)t->h1);
    cJSON_AddNumberToObject(obj, "h2", (double)t->h2);
    cJSON_AddNumberToObject(obj, "total_probes", (double)t->total_probes);
    cJSON_AddNumberToObject(obj, "collisions", (double)t->collisions);
    cJSON_AddBoolToObject(obj, "hit", t->hit ? 1 : 0);
    if (t->hit) {
        cJSON_AddStringToObject(obj, "found_kind", hash_kind_name(t->found_kind));
        cJSON_AddNumberToObject(obj, "found_index", t->found_index);
    }
    for (i = 0; i < t->probes_recorded; ++i) {
        cJSON_AddItemToArray(seq, cJSON_CreateNumber((double)t->probe_indices[i]));
    }
    cJSON_AddItemToObject(obj, "probe_sequence", seq);
    return obj;
}

cJSON *json_build_hash_table(const GameState *gs, const HashProbeTrace *optional_probe) {
    cJSON *obj = cJSON_CreateObject();
    cJSON *slots = cJSON_CreateArray();
    cJSON *collisions = cJSON_CreateArray();
    size_t i;
    double lf = (gs->id_table.capacity > 0)
                    ? ((double)gs->id_table.count / (double)gs->id_table.capacity)
                    : 0.0;

    cJSON_AddNumberToObject(obj, "capacity", (double)gs->id_table.capacity);
    cJSON_AddNumberToObject(obj, "count", (double)gs->id_table.count);
    cJSON_AddNumberToObject(obj, "load_factor", lf);
    for (i = 0; i < gs->id_table.capacity; ++i) {
        const HashSlot *sl = &gs->id_table.slots[i];
        cJSON *s = cJSON_CreateObject();
        cJSON_AddNumberToObject(s, "slot", (double)i);
        if (sl->state == SLOT_OCCUPIED) {
            HashProbeTrace probe;
            int out_kind = HASH_KIND_NONE, out_idx = -1;
            cJSON_AddStringToObject(s, "state", "OCCUPIED");
            cJSON_AddStringToObject(s, "key", sl->key);
            cJSON_AddStringToObject(s, "kind", hash_kind_name(sl->kind));
            cJSON_AddNumberToObject(s, "index", sl->index);
            if (hash_table_lookup(&gs->id_table, sl->key, &out_kind, &out_idx, &probe) &&
                probe.collisions > 0) {
                cJSON_AddItemToArray(collisions, json_build_hash_trace(&probe));
            }
        } else if (sl->state == SLOT_DELETED) {
            cJSON_AddStringToObject(s, "state", "DELETED");
        } else {
            cJSON_AddStringToObject(s, "state", "EMPTY");
        }
        cJSON_AddItemToArray(slots, s);
    }
    cJSON_AddItemToObject(obj, "slots", slots);
    cJSON_AddItemToObject(obj, "collision_examples", collisions);

    if (optional_probe) {
        cJSON_AddItemToObject(obj, "probe_trace", json_build_hash_trace(optional_probe));
    } else if (gs->has_last_hash_trace) {
        cJSON_AddItemToObject(obj, "last_trace", json_build_hash_trace(&gs->last_hash_trace));
    }
    return obj;
}

cJSON *json_build_stack(const GameState *gs) {
    cJSON *obj = cJSON_CreateObject();
    cJSON *items = cJSON_CreateArray();
    int i;

    cJSON_AddNumberToObject(obj, "top", gs->history_stack.top);
    cJSON_AddNumberToObject(obj, "size", stack_size(&gs->history_stack));
    cJSON_AddNumberToObject(obj, "capacity", gs->history_stack.capacity);
    for (i = 0; i <= gs->history_stack.top; ++i) {
        const HistoryEntry *e = &gs->history_stack.items[i];
        cJSON *item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "link_id", e->link_id);
        cJSON_AddStringToObject(item, "evidence_a_id", e->evidence_a_id);
        cJSON_AddStringToObject(item, "evidence_b_id", e->evidence_b_id);
        cJSON_AddStringToObject(item, "relation", e->relation);
        cJSON_AddItemToArray(items, item);
    }
    cJSON_AddItemToObject(obj, "items", items);
    return obj;
}

static cJSON *build_expr_node_json(const ExprNode *node, const char *path) {
    cJSON *obj;
    char left_p[MM_EXPR_TOKEN_MAX];
    char right_p[MM_EXPR_TOKEN_MAX];
    if (!node) {
        return cJSON_CreateNull();
    }
    obj = cJSON_CreateObject();
    cJSON_AddStringToObject(obj, "token", node->token);
    cJSON_AddStringToObject(obj, "node_path", path ? path : "R");
    if (node->type == EXPR_NODE_OPERAND) {
        cJSON_AddStringToObject(obj, "type", "OPERAND");
    } else if (node->type == EXPR_NODE_AND) {
        cJSON_AddStringToObject(obj, "type", "AND");
    } else {
        cJSON_AddStringToObject(obj, "type", "OR");
    }
    snprintf(left_p, sizeof(left_p), "%sL", path ? path : "R");
    snprintf(right_p, sizeof(right_p), "%sR", path ? path : "R");
    cJSON_AddItemToObject(obj, "left", build_expr_node_json(node->left, left_p));
    cJSON_AddItemToObject(obj, "right", build_expr_node_json(node->right, right_p));
    return obj;
}

cJSON *json_build_expression_tree(GameState *gs) {
    const Case *c = gs->case_data;
    cJSON *obj = cJSON_CreateObject();
    cJSON *operands = cJSON_CreateArray();
    cJSON *build_steps = cJSON_CreateArray();
    ExprEvalTrace et;
    ExprBuildTrace bt;
    bool satisfied = game_is_proof_satisfied_now(gs, &et);
    int i, j;

    expr_trace_postfix_build(c->postfix_proof_expr, &bt);

    cJSON_AddStringToObject(obj, "postfix", c->postfix_proof_expr);
    cJSON_AddNumberToObject(obj, "node_count", expr_count_nodes(gs->proof_tree));
    cJSON_AddBoolToObject(obj, "satisfied", satisfied ? 1 : 0);
    cJSON_AddItemToObject(obj, "tree", build_expr_node_json(gs->proof_tree, "R"));
    cJSON_AddItemToObject(obj, "evaluation_trace", build_eval_trace_json(&et));

    for (i = 0; i < bt.step_count; ++i) {
        const ExprBuildStep *bs = &bt.steps[i];
        cJSON *st = cJSON_CreateObject();
        cJSON *stk = cJSON_CreateArray();
        cJSON_AddStringToObject(st, "token", bs->token);
        cJSON_AddBoolToObject(st, "is_operator", bs->is_operator ? 1 : 0);
        cJSON_AddStringToObject(st, "action", bs->action);
        cJSON_AddStringToObject(st, "note", bs->note);
        for (j = 0; j < bs->stack_size; ++j) {
            cJSON_AddItemToArray(stk, cJSON_CreateString(bs->stack_items[j]));
        }
        cJSON_AddItemToObject(st, "stack", stk);
        cJSON_AddItemToArray(build_steps, st);
    }
    cJSON_AddItemToObject(obj, "build_steps", build_steps);

    for (i = 0; i < c->link_rule_count; ++i) {
        const LinkRule *r = &c->link_rules[i];
        cJSON *op = cJSON_CreateObject();
        cJSON_AddStringToObject(op, "id", r->id);
        cJSON_AddBoolToObject(op, "active", gs->link_accepted[i] ? 1 : 0);
        cJSON_AddBoolToObject(op, "constrains_suspects", r->constrains_suspects ? 1 : 0);
        cJSON_AddStringToObject(op, "evidence_a_id", r->evidence_a_id);
        cJSON_AddStringToObject(op, "evidence_b_id", r->evidence_b_id);
        cJSON_AddStringToObject(op, "relation", r->relation_label);
        cJSON_AddStringToObject(op, "consequence", r->consequence);
        cJSON_AddItemToArray(operands, op);
    }
    cJSON_AddItemToObject(obj, "operands", operands);
    return obj;
}

static cJSON *build_suspect_id_array(const Case *c, const SuspectSet *set) {
    cJSON *arr = cJSON_CreateArray();
    int i;
    for (i = 0; i < c->suspect_count; ++i) {
        if (suspect_set_contains(set, i)) {
            cJSON_AddItemToArray(arr, cJSON_CreateString(c->suspects[i].id));
        }
    }
    return arr;
}

cJSON *json_build_candidates(const GameState *gs) {
    const Case *c = gs->case_data;
    cJSON *obj = cJSON_CreateObject();
    cJSON *filters = cJSON_CreateArray();
    cJSON *suspects_arr = cJSON_CreateArray();
    cJSON *all_rules = cJSON_CreateArray();
    cJSON *elim_steps = cJSON_CreateArray();
    SuspectSet running;
    int i, j;

    for (i = 0; i < c->suspect_count; ++i) {
        cJSON *so = cJSON_CreateObject();
        cJSON_AddStringToObject(so, "id", c->suspects[i].id);
        cJSON_AddStringToObject(so, "name", c->suspects[i].name);
        cJSON_AddStringToObject(so, "role", c->suspects[i].role);
        cJSON_AddItemToArray(suspects_arr, so);
    }
    cJSON_AddItemToObject(obj, "suspects", suspects_arr);

    for (i = 0; i < c->link_rule_count; ++i) {
        const LinkRule *r = &c->link_rules[i];
        cJSON *ar = cJSON_CreateObject();
        cJSON_AddStringToObject(ar, "id", r->id);
        cJSON_AddBoolToObject(ar, "active", gs->link_accepted[i] ? 1 : 0);
        cJSON_AddBoolToObject(ar, "constrains_suspects", r->constrains_suspects ? 1 : 0);
        cJSON_AddStringToObject(ar, "evidence_a_id", r->evidence_a_id);
        cJSON_AddStringToObject(ar, "evidence_b_id", r->evidence_b_id);
        cJSON_AddStringToObject(ar, "relation", r->relation_label);
        cJSON_AddStringToObject(ar, "consequence", r->consequence);
        cJSON_AddItemToObject(ar, "matching_suspect_ids",
                              build_suspect_id_array(c, &r->matching_suspects));
        cJSON_AddItemToArray(all_rules, ar);

        if (gs->link_accepted[i]) {
            cJSON *f = cJSON_CreateObject();
            cJSON_AddStringToObject(f, "link_id", r->id);
            cJSON_AddBoolToObject(f, "constrains_suspects", r->constrains_suspects ? 1 : 0);
            cJSON_AddStringToObject(f, "evidence_a_id", r->evidence_a_id);
            cJSON_AddStringToObject(f, "evidence_b_id", r->evidence_b_id);
            cJSON_AddStringToObject(f, "relation", r->relation_label);
            cJSON_AddStringToObject(f, "consequence", r->consequence);
            cJSON_AddItemToObject(f, "matching_suspects",
                                  build_candidate_array(c, &r->matching_suspects));
            cJSON_AddItemToArray(filters, f);
        }
    }

    /* Compute progressive step-by-step set intersection strictly in C. */
    suspect_set_init_all(&running, c->suspect_count);
    for (i = 0; i < c->link_rule_count; ++i) {
        if (!gs->link_accepted[i]) {
            continue;
        }
        const LinkRule *r = &c->link_rules[i];
        SuspectSet prev = running;
        cJSON *step = cJSON_CreateObject();
        cJSON *elim_now = cJSON_CreateArray();

        if (r->constrains_suspects) {
            suspect_set_intersect(&running, &r->matching_suspects);
        }
        for (j = 0; j < c->suspect_count; ++j) {
            if (suspect_set_contains(&prev, j) && !suspect_set_contains(&running, j)) {
                cJSON_AddItemToArray(elim_now, cJSON_CreateString(c->suspects[j].id));
            }
        }
        cJSON_AddStringToObject(step, "link_id", r->id);
        cJSON_AddStringToObject(step, "relation", r->relation_label);
        cJSON_AddBoolToObject(step, "constrains_suspects", r->constrains_suspects ? 1 : 0);
        cJSON_AddItemToObject(step, "rule_matches", build_suspect_id_array(c, &r->matching_suspects));
        cJSON_AddItemToObject(step, "eliminated_now", elim_now);
        cJSON_AddItemToObject(step, "remaining_after", build_suspect_id_array(c, &running));
        cJSON_AddNumberToObject(step, "remaining_count", running.count);
        cJSON_AddItemToArray(elim_steps, step);
    }

    cJSON_AddItemToObject(obj, "active_filters", filters);
    cJSON_AddItemToObject(obj, "all_rules", all_rules);
    cJSON_AddItemToObject(obj, "elimination_steps", elim_steps);
    cJSON_AddNumberToObject(obj, "remaining_count", gs->current_candidates.count);
    cJSON_AddItemToObject(obj, "remaining",
                          build_candidate_array(c, &gs->current_candidates));
    return obj;
}

cJSON *json_build_adjacency(const GameState *gs) {
    const Graph *g = &gs->graph;
    cJSON *arr = cJSON_CreateArray();
    int i;

    for (i = 0; i < g->vertex_count; ++i) {
        const GraphVertex *v = &g->vertices[i];
        const GraphAdjNode *adj = g->adj_lists[i];
        cJSON *entry = cJSON_CreateObject();
        cJSON *neighbours = cJSON_CreateArray();

        cJSON_AddNumberToObject(entry, "vertex_index", i);
        cJSON_AddStringToObject(entry, "id", v->id);
        cJSON_AddStringToObject(entry, "name", v->name);
        cJSON_AddStringToObject(entry, "type", graph_vertex_type_name(v->type));
        cJSON_AddBoolToObject(entry, "visible", v->visible ? 1 : 0);

        while (adj != NULL) {
            cJSON *n = cJSON_CreateObject();
            cJSON_AddNumberToObject(n, "dest_vertex", adj->dest_vertex);
            cJSON_AddStringToObject(n, "dest_id", g->vertices[adj->dest_vertex].id);
            cJSON_AddStringToObject(n, "label", adj->label);
            cJSON_AddItemToArray(neighbours, n);
            adj = adj->next;
        }
        cJSON_AddItemToObject(entry, "neighbours", neighbours);
        cJSON_AddItemToArray(arr, entry);
    }
    return arr;
}

cJSON *json_build_statistics(const GameState *gs) {
    InvestigationReport rep;
    const InvestigationStats *st = &gs->stats;
    cJSON *obj = cJSON_CreateObject();
    cJSON *score = cJSON_CreateObject();

    game_get_report(gs, &rep);

    cJSON_AddBoolToObject(obj, "solved", st->solved ? 1 : 0);
    cJSON_AddNumberToObject(obj, "duration_seconds", (double)stats_get_elapsed_seconds(st));
    cJSON_AddNumberToObject(obj, "evidence_discovered", st->evidence_discovered);
    cJSON_AddNumberToObject(obj, "playable_evidence_total", st->playable_evidence_total);
    cJSON_AddNumberToObject(obj, "suspects_interviewed", st->suspects_interviewed);
    cJSON_AddNumberToObject(obj, "total_suspects", st->total_suspects);
    cJSON_AddNumberToObject(obj, "questions_asked", st->questions_asked);
    cJSON_AddNumberToObject(obj, "contradictions_identified", st->contradictions_identified);
    cJSON_AddNumberToObject(obj, "total_contradictions", st->total_contradictions);
    cJSON_AddNumberToObject(obj, "valid_connections", st->valid_connections);
    cJSON_AddNumberToObject(obj, "incorrect_connection_attempts", st->incorrect_connection_attempts);
    cJSON_AddNumberToObject(obj, "hypotheses_created", st->hypotheses_created);
    cJSON_AddNumberToObject(obj, "accusation_attempts", st->accusation_attempts);
    cJSON_AddNumberToObject(obj, "hints_used", st->hints_used);
    cJSON_AddBoolToObject(obj, "red_herring_explained", st->red_herring_explained ? 1 : 0);

    cJSON_AddNumberToObject(score, "base_score", rep.base_score);
    cJSON_AddNumberToObject(score, "evidence_score", rep.evidence_score);
    cJSON_AddNumberToObject(score, "contradiction_score", rep.contradiction_score);
    cJSON_AddNumberToObject(score, "interview_score", rep.interview_score);
    cJSON_AddNumberToObject(score, "red_herring_score", rep.red_herring_score);
    cJSON_AddNumberToObject(score, "precision_score", rep.precision_score);
    cJSON_AddNumberToObject(score, "penalty_points", rep.penalty_points);
    cJSON_AddNumberToObject(score, "total_score", rep.total_score);
    cJSON_AddStringToObject(score, "rank_title", rep.rank_title);
    cJSON_AddItemToObject(obj, "report", score);

    return obj;
}

cJSON *json_build_resolution(const GameState *gs) {
    const Case *c = gs->case_data;
    cJSON *obj = cJSON_CreateObject();
    cJSON *cited = cJSON_CreateArray();
    int i;

    cJSON_AddBoolToObject(obj, "solved", gs->solved ? 1 : 0);
    if (gs->solved_suspect_index >= 0 && gs->solved_suspect_index < c->suspect_count) {
        const Suspect *s = &c->suspects[gs->solved_suspect_index];
        cJSON *s_obj = cJSON_CreateObject();
        cJSON_AddStringToObject(s_obj, "id", s->id);
        cJSON_AddStringToObject(s_obj, "name", s->name);
        cJSON_AddStringToObject(s_obj, "role", s->role);
        cJSON_AddItemToObject(obj, "suspect", s_obj);
    }
    if (gs->solved_method_index >= 0 && gs->solved_method_index < c->method_count) {
        const MethodChoice *m = &c->methods[gs->solved_method_index];
        cJSON *m_obj = cJSON_CreateObject();
        cJSON_AddStringToObject(m_obj, "id", m->id);
        cJSON_AddStringToObject(m_obj, "name", m->name);
        cJSON_AddStringToObject(m_obj, "description", m->description);
        cJSON_AddItemToObject(obj, "method", m_obj);
    }
    for (i = 0; i < gs->solved_cited_count; ++i) {
        int r_idx = gs->solved_cited_links[i];
        if (r_idx >= 0 && r_idx < c->link_rule_count) {
            const LinkRule *r = &c->link_rules[r_idx];
            cJSON *l_obj = cJSON_CreateObject();
            cJSON_AddStringToObject(l_obj, "id", r->id);
            cJSON_AddStringToObject(l_obj, "evidence_a_id", r->evidence_a_id);
            cJSON_AddStringToObject(l_obj, "evidence_b_id", r->evidence_b_id);
            cJSON_AddStringToObject(l_obj, "relation", r->relation_label);
            cJSON_AddStringToObject(l_obj, "consequence", r->consequence);
            cJSON_AddItemToArray(cited, l_obj);
        }
    }
    cJSON_AddItemToObject(obj, "cited_links", cited);

    if (gs->solved_epilogue_index >= 0 && gs->solved_epilogue_index < c->evidence_count) {
        const Evidence *ep = &c->evidence[gs->solved_epilogue_index];
        cJSON *ep_obj = cJSON_CreateObject();
        cJSON_AddStringToObject(ep_obj, "id", ep->id);
        cJSON_AddStringToObject(ep_obj, "title", ep->title);
        cJSON_AddStringToObject(ep_obj, "text", ep->text);
        cJSON_AddItemToObject(obj, "epilogue", ep_obj);
    }
    if (c->solved_walkthrough) {
        cJSON_AddStringToObject(obj, "walkthrough", c->solved_walkthrough);
    }
    cJSON_AddItemToObject(obj, "statistics", json_build_statistics(gs));
    return obj;
}

cJSON *json_build_whatif_state(GameState *gs, const char *message) {
    const Case *c = gs->case_data;
    cJSON *obj = cJSON_CreateObject();
    cJSON *links = cJSON_CreateArray();
    ExprEvalTrace et;
    SuspectSet orig_candidates;
    bool satisfied = game_is_proof_satisfied_now(gs, &et);
    int i;

    deduction_recompute_candidates(c, gs->whatif.snapshot.link_accepted, &orig_candidates);

    if (message) {
        cJSON_AddStringToObject(obj, "message", message);
    }
    cJSON_AddBoolToObject(obj, "whatif_active", gs->whatif.active ? 1 : 0);
    cJSON_AddBoolToObject(obj, "solved", gs->solved ? 1 : 0);
    cJSON_AddBoolToObject(obj, "proof_satisfied", satisfied ? 1 : 0);
    cJSON_AddNumberToObject(obj, "candidate_count", gs->current_candidates.count);
    cJSON_AddItemToObject(obj, "candidates", build_candidate_array(c, &gs->current_candidates));
    cJSON_AddNumberToObject(obj, "original_candidate_count", orig_candidates.count);
    cJSON_AddItemToObject(obj, "original_candidates", build_candidate_array(c, &orig_candidates));
    cJSON_AddItemToObject(obj, "eval_trace", build_eval_trace_json(&et));
    cJSON_AddItemToObject(obj, "expression_tree", json_build_expression_tree(gs));
    cJSON_AddItemToObject(obj, "graph", json_build_graph(gs, true));

    for (i = 0; i < c->link_rule_count; ++i) {
        const LinkRule *r = &c->link_rules[i];
        int j;
        bool has_a = false, has_b = false;
        cJSON *l = cJSON_CreateObject();

        for (j = 0; j < c->evidence_count; ++j) {
            if (strcmp(c->evidence[j].id, r->evidence_a_id) == 0 && gs->evidence_discovered[j]) {
                has_a = true;
            }
            if (strcmp(c->evidence[j].id, r->evidence_b_id) == 0 && gs->evidence_discovered[j]) {
                has_b = true;
            }
        }
        cJSON_AddStringToObject(l, "id", r->id);
        cJSON_AddBoolToObject(l, "active", gs->link_accepted[i] ? 1 : 0);
        cJSON_AddBoolToObject(l, "originally_active", gs->whatif.snapshot.link_accepted[i] ? 1 : 0);
        cJSON_AddBoolToObject(l, "evidence_discovered",
                              (gs->whatif.snapshot.link_accepted[i] || (has_a && has_b)) ? 1 : 0);
        cJSON_AddBoolToObject(l, "constrains_suspects", r->constrains_suspects ? 1 : 0);
        cJSON_AddStringToObject(l, "evidence_a_id", r->evidence_a_id);
        cJSON_AddStringToObject(l, "evidence_b_id", r->evidence_b_id);
        cJSON_AddStringToObject(l, "relation", r->relation_label);
        cJSON_AddStringToObject(l, "consequence", r->consequence);
        cJSON_AddItemToArray(links, l);
    }
    cJSON_AddItemToObject(obj, "links", links);
    return obj;
}
