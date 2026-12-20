#include "case_model.h"
#include "expression.h"

#include <stdio.h>
#include <string.h>

void suspect_set_init_empty(SuspectSet *set, int total_suspects) {
    int i;
    if (!set) {
        return;
    }
    if (total_suspects < 0) {
        total_suspects = 0;
    }
    if (total_suspects > MM_MAX_SUSPECTS) {
        total_suspects = MM_MAX_SUSPECTS;
    }
    set->total_suspects = total_suspects;
    set->count = 0;
    for (i = 0; i < MM_MAX_SUSPECTS; ++i) {
        set->members[i] = false;
    }
}

void suspect_set_init_all(SuspectSet *set, int total_suspects) {
    int i;
    suspect_set_init_empty(set, total_suspects);
    if (!set) {
        return;
    }
    for (i = 0; i < set->total_suspects; ++i) {
        set->members[i] = true;
    }
    set->count = set->total_suspects;
}

void suspect_set_add(SuspectSet *set, int suspect_index) {
    if (!set || suspect_index < 0 || suspect_index >= set->total_suspects) {
        return;
    }
    if (!set->members[suspect_index]) {
        set->members[suspect_index] = true;
        set->count++;
    }
}

void suspect_set_intersect(SuspectSet *dest, const SuspectSet *src) {
    int i;
    int new_count = 0;
    if (!dest || !src) {
        return;
    }
    if (dest->total_suspects != src->total_suspects) {
        return;
    }
    for (i = 0; i < dest->total_suspects; ++i) {
        dest->members[i] = dest->members[i] && src->members[i];
        if (dest->members[i]) {
            new_count++;
        }
    }
    dest->count = new_count;
}

bool suspect_set_contains(const SuspectSet *set, int suspect_index) {
    if (!set || suspect_index < 0 || suspect_index >= set->total_suspects) {
        return false;
    }
    return set->members[suspect_index];
}

int suspect_set_first_index(const SuspectSet *set) {
    int i;
    if (!set) {
        return -1;
    }
    for (i = 0; i < set->total_suspects; ++i) {
        if (set->members[i]) {
            return i;
        }
    }
    return -1;
}

static int find_evidence_linear(const Case *c, const char *id) {
    int i;
    if (!c || !id) {
        return -1;
    }
    for (i = 0; i < c->evidence_count; ++i) {
        if (c->evidence[i].id && strcmp(c->evidence[i].id, id) == 0) {
            return i;
        }
    }
    return -1;
}

static int find_suspect_linear(const Case *c, const char *id) {
    int i;
    if (!c || !id) {
        return -1;
    }
    for (i = 0; i < c->suspect_count; ++i) {
        if (c->suspects[i].id && strcmp(c->suspects[i].id, id) == 0) {
            return i;
        }
    }
    return -1;
}

static int find_link_rule_linear(const Case *c, const char *id) {
    int i;
    if (!c || !id) {
        return -1;
    }
    for (i = 0; i < c->link_rule_count; ++i) {
        if (c->link_rules[i].id && strcmp(c->link_rules[i].id, id) == 0) {
            return i;
        }
    }
    return -1;
}

static int find_location_action_linear(const Case *c, const char *id) {
    int i;
    if (!c || !id) {
        return -1;
    }
    for (i = 0; i < c->location_action_count; ++i) {
        if (c->location_actions[i].id && strcmp(c->location_actions[i].id, id) == 0) {
            return i;
        }
    }
    return -1;
}

static int find_dialogue_node_linear(const Case *c, const char *id) {
    int i;
    if (!c || !id) {
        return -1;
    }
    for (i = 0; i < c->dialogue_node_count; ++i) {
        if (c->dialogue_nodes[i].id && strcmp(c->dialogue_nodes[i].id, id) == 0) {
            return i;
        }
    }
    return -1;
}

static bool has_relation_label(const Case *c, const char *label) {
    int i;
    if (!c || !label) {
        return false;
    }
    for (i = 0; i < c->relation_count; ++i) {
        if (c->relation_labels[i] && strcmp(c->relation_labels[i], label) == 0) {
            return true;
        }
    }
    return false;
}

static bool record_unique_id(const char *seen[256], int *seen_count,
                             const char *id, char *err_buf, int err_cap,
                             const char *context) {
    int i;
    if (!id || id[0] == '\0') {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Missing or empty ID in %s.", context);
        }
        return false;
    }
    for (i = 0; i < *seen_count; ++i) {
        if (strcmp(seen[i], id) == 0) {
            if (err_buf && err_cap > 0) {
                snprintf(err_buf, (size_t)err_cap, "Duplicate ID '%s' found (%s).", id, context);
            }
            return false;
        }
    }
    if (*seen_count < 256) {
        seen[(*seen_count)++] = id;
    }
    return true;
}

static bool validate_expr_leaf_refs(const Case *c, const ExprNode *node,
                                    char *err_buf, int err_cap) {
    if (!node) {
        return true;
    }
    if (node->type == EXPR_NODE_OPERAND) {
        if (find_link_rule_linear(c, node->token) < 0) {
            if (err_buf && err_cap > 0) {
                snprintf(err_buf, (size_t)err_cap,
                         "Proof expression references unknown link ID '%s'.",
                         node->token);
            }
            return false;
        }
        return true;
    }
    return validate_expr_leaf_refs(c, node->left, err_buf, err_cap) &&
           validate_expr_leaf_refs(c, node->right, err_buf, err_cap);
}

bool case_validate(const Case *c, char *err_buf, int err_cap) {
    int i;
    int j;
    int correct_methods = 0;
    const char *seen_global_ids[256];
    int seen_global_count = 0;
    const char *seen_loc_ids[MM_MAX_LOCATIONS];
    int seen_loc_count = 0;
    const char *seen_node_ids[MM_MAX_DIALOGUE_NODES];
    int seen_node_count = 0;
    ExprNode *tmp_tree = NULL;
    char expr_err[128];

    if (!c) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Case pointer is NULL.");
        }
        return false;
    }

    if (c->suspect_count <= 0 || c->suspect_count > MM_MAX_SUSPECTS) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Invalid suspect count: %d.", c->suspect_count);
        }
        return false;
    }
    if (c->location_count <= 0 || c->location_count > MM_MAX_LOCATIONS) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Invalid location count: %d.", c->location_count);
        }
        return false;
    }
    if (c->location_action_count < 0 || c->location_action_count > MM_MAX_LOCATION_ACTIONS) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Invalid location action count: %d.",
                     c->location_action_count);
        }
        return false;
    }
    if (c->evidence_count <= 0 || c->evidence_count > MM_MAX_EVIDENCE) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Invalid evidence count: %d.", c->evidence_count);
        }
        return false;
    }
    if (c->relation_count <= 0 || c->relation_count > MM_MAX_RELATIONS) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Invalid relation count: %d.", c->relation_count);
        }
        return false;
    }
    if (c->link_rule_count < 0 || c->link_rule_count > MM_MAX_LINKS) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Invalid link rule count: %d.", c->link_rule_count);
        }
        return false;
    }
    if (c->method_count <= 0 || c->method_count > MM_MAX_METHODS) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Invalid method count: %d.", c->method_count);
        }
        return false;
    }
    if (c->pair_hint_count < 0 || c->pair_hint_count > MM_MAX_PAIR_HINTS) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Invalid pair hint count: %d.", c->pair_hint_count);
        }
        return false;
    }
    if (c->dialogue_node_count < 0 || c->dialogue_node_count > MM_MAX_DIALOGUE_NODES) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Invalid dialogue node count: %d.",
                     c->dialogue_node_count);
        }
        return false;
    }
    if (c->contradiction_count < 0 || c->contradiction_count > MM_MAX_CONTRADICTIONS) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Invalid contradiction count: %d.",
                     c->contradiction_count);
        }
        return false;
    }
    if (c->hint_count < 0 || c->hint_count > MM_MAX_CASE_HINTS) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Invalid hint count: %d.", c->hint_count);
        }
        return false;
    }

    for (i = 0; i < c->location_count; ++i) {
        if (!record_unique_id(seen_loc_ids, &seen_loc_count,
                              c->locations[i].id, err_buf, err_cap, "locations")) {
            return false;
        }
    }

    for (i = 0; i < c->location_action_count; ++i) {
        if (!record_unique_id(seen_global_ids, &seen_global_count,
                              c->location_actions[i].id, err_buf, err_cap, "location_actions")) {
            return false;
        }
        if (c->location_actions[i].location_index < 0 ||
            c->location_actions[i].location_index >= c->location_count) {
            if (err_buf && err_cap > 0) {
                snprintf(err_buf, (size_t)err_cap,
                         "Location action %d has invalid location index.", i);
            }
            return false;
        }
    }

    for (i = 0; i < c->suspect_count; ++i) {
        if (!record_unique_id(seen_global_ids, &seen_global_count,
                              c->suspects[i].id, err_buf, err_cap, "suspects")) {
            return false;
        }
        if (!c->suspects[i].name) {
            if (err_buf && err_cap > 0) {
                snprintf(err_buf, (size_t)err_cap, "Suspect %d missing name.", i);
            }
            return false;
        }
    }

    for (i = 0; i < c->evidence_count; ++i) {
        if (!record_unique_id(seen_global_ids, &seen_global_count,
                              c->evidence[i].id, err_buf, err_cap, "evidence")) {
            return false;
        }
        if (c->evidence[i].location_index < 0 ||
            c->evidence[i].location_index >= c->location_count) {
            if (err_buf && err_cap > 0) {
                snprintf(err_buf, (size_t)err_cap, "Evidence %s has invalid location index.",
                         c->evidence[i].id);
            }
            return false;
        }
        if (c->evidence[i].requires_unlock) {
            if (!c->evidence[i].unlock_action_id ||
                find_location_action_linear(c, c->evidence[i].unlock_action_id) < 0) {
                if (err_buf && err_cap > 0) {
                    snprintf(err_buf, (size_t)err_cap,
                             "Evidence %s references unknown unlock action.",
                             c->evidence[i].id);
                }
                return false;
            }
        }
    }

    for (i = 0; i < c->relation_count; ++i) {
        if (!c->relation_labels[i] || c->relation_labels[i][0] == '\0') {
            if (err_buf && err_cap > 0) {
                snprintf(err_buf, (size_t)err_cap, "Empty relation label at index %d.", i);
            }
            return false;
        }
    }

    for (i = 0; i < c->link_rule_count; ++i) {
        const LinkRule *rule = &c->link_rules[i];
        int idx_a;
        int idx_b;

        if (!record_unique_id(seen_global_ids, &seen_global_count,
                              rule->id, err_buf, err_cap, "link_rules")) {
            return false;
        }
        idx_a = find_evidence_linear(c, rule->evidence_a_id);
        idx_b = find_evidence_linear(c, rule->evidence_b_id);
        if (idx_a < 0 || idx_b < 0 || idx_a == idx_b) {
            if (err_buf && err_cap > 0) {
                snprintf(err_buf, (size_t)err_cap, "Link rule %s references invalid evidence.",
                         rule->id);
            }
            return false;
        }
        if (c->evidence[idx_a].is_epilogue || c->evidence[idx_b].is_epilogue) {
            if (err_buf && err_cap > 0) {
                snprintf(err_buf, (size_t)err_cap, "Link rule %s cannot reference epilogue evidence.",
                         rule->id);
            }
            return false;
        }
        if (!has_relation_label(c, rule->relation_label)) {
            if (err_buf && err_cap > 0) {
                snprintf(err_buf, (size_t)err_cap, "Link rule %s uses unknown relation label.",
                         rule->id);
            }
            return false;
        }
        if (rule->matching_suspects.total_suspects != c->suspect_count) {
            if (err_buf && err_cap > 0) {
                snprintf(err_buf, (size_t)err_cap, "Link rule %s has mismatched suspect set size.",
                         rule->id);
            }
            return false;
        }
    }

    for (i = 0; i < c->method_count; ++i) {
        if (!record_unique_id(seen_global_ids, &seen_global_count,
                              c->methods[i].id, err_buf, err_cap, "methods")) {
            return false;
        }
        if (c->methods[i].is_correct) {
            correct_methods++;
        }
    }
    if (correct_methods != 1) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Case must define exactly 1 correct method (found %d).",
                     correct_methods);
        }
        return false;
    }

    if (c->epilogue_evidence_id && find_evidence_linear(c, c->epilogue_evidence_id) < 0) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Epilogue evidence ID '%s' not found.",
                     c->epilogue_evidence_id);
        }
        return false;
    }

    for (i = 0; i < c->pair_hint_count; ++i) {
        if (find_evidence_linear(c, c->pair_hints[i].evidence_a_id) < 0 ||
            find_evidence_linear(c, c->pair_hints[i].evidence_b_id) < 0) {
            if (err_buf && err_cap > 0) {
                snprintf(err_buf, (size_t)err_cap, "Pair hint %d references unknown evidence.", i);
            }
            return false;
        }
    }

    /* Validate dialogue nodes, choices, and suspect root references. */
    for (i = 0; i < c->dialogue_node_count; ++i) {
        const DialogueNode *dn = &c->dialogue_nodes[i];
        if (!record_unique_id(seen_node_ids, &seen_node_count,
                              dn->id, err_buf, err_cap, "dialogue_nodes")) {
            return false;
        }
        if (find_suspect_linear(c, dn->suspect_id) < 0) {
            if (err_buf && err_cap > 0) {
                snprintf(err_buf, (size_t)err_cap,
                         "Dialogue node %s references unknown suspect.", dn->id);
            }
            return false;
        }
        if (dn->choice_count < 0 || dn->choice_count > MM_MAX_DIALOGUE_CHOICES) {
            if (err_buf && err_cap > 0) {
                snprintf(err_buf, (size_t)err_cap,
                         "Dialogue node %s has invalid choice count.", dn->id);
            }
            return false;
        }
    }

    for (i = 0; i < c->suspect_count; ++i) {
        if (c->suspects[i].dialogue_root_id &&
            find_dialogue_node_linear(c, c->suspects[i].dialogue_root_id) < 0) {
            if (err_buf && err_cap > 0) {
                snprintf(err_buf, (size_t)err_cap,
                         "Suspect %s dialogue_root_id '%s' not found.",
                         c->suspects[i].id, c->suspects[i].dialogue_root_id);
            }
            return false;
        }
    }

    for (i = 0; i < c->dialogue_node_count; ++i) {
        const DialogueNode *dn = &c->dialogue_nodes[i];
        for (j = 0; j < dn->choice_count; ++j) {
            const DialogueChoice *ch = &dn->choices[j];
            if (!ch->next_node_id || find_dialogue_node_linear(c, ch->next_node_id) < 0) {
                if (err_buf && err_cap > 0) {
                    snprintf(err_buf, (size_t)err_cap,
                             "Dialogue node %s choice %d references unknown next_node_id.",
                             dn->id, j);
                }
                return false;
            }
            if (ch->condition_type == DCOND_EVIDENCE_DISCOVERED &&
                find_evidence_linear(c, ch->condition_target_id) < 0) {
                if (err_buf && err_cap > 0) {
                    snprintf(err_buf, (size_t)err_cap,
                             "Dialogue node %s choice %d references unknown evidence condition.",
                             dn->id, j);
                }
                return false;
            }
            if (ch->condition_type == DCOND_NODE_VISITED &&
                find_dialogue_node_linear(c, ch->condition_target_id) < 0) {
                if (err_buf && err_cap > 0) {
                    snprintf(err_buf, (size_t)err_cap,
                             "Dialogue node %s choice %d references unknown node condition.",
                             dn->id, j);
                }
                return false;
            }
            if (ch->condition_type == DCOND_LINK_ACCEPTED &&
                find_link_rule_linear(c, ch->condition_target_id) < 0) {
                if (err_buf && err_cap > 0) {
                    snprintf(err_buf, (size_t)err_cap,
                             "Dialogue node %s choice %d references unknown link condition.",
                             dn->id, j);
                }
                return false;
            }
        }
    }

    /* Validate contradictions */
    for (i = 0; i < c->contradiction_count; ++i) {
        const ContradictionRule *cr = &c->contradictions[i];
        int ev_idx;
        if (!record_unique_id(seen_global_ids, &seen_global_count,
                              cr->id, err_buf, err_cap, "contradictions")) {
            return false;
        }
        if (find_suspect_linear(c, cr->suspect_id) < 0) {
            if (err_buf && err_cap > 0) {
                snprintf(err_buf, (size_t)err_cap,
                         "Contradiction %s references unknown suspect.", cr->id);
            }
            return false;
        }
        ev_idx = find_evidence_linear(c, cr->evidence_id);
        if (ev_idx < 0 || c->evidence[ev_idx].is_epilogue) {
            if (err_buf && err_cap > 0) {
                snprintf(err_buf, (size_t)err_cap,
                         "Contradiction %s references invalid or epilogue evidence.", cr->id);
            }
            return false;
        }
        if (find_dialogue_node_linear(c, cr->claim_node_id) < 0 ||
            find_dialogue_node_linear(c, cr->unlock_node_id) < 0) {
            if (err_buf && err_cap > 0) {
                snprintf(err_buf, (size_t)err_cap,
                         "Contradiction %s references unknown dialogue node.", cr->id);
            }
            return false;
        }
    }

    /* Validate postfix proof expression and every operand link reference. */
    if (!c->postfix_proof_expr || c->postfix_proof_expr[0] == '\0') {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Missing postfix proof expression.");
        }
        return false;
    }
    if (expr_build_from_postfix(c->postfix_proof_expr, &tmp_tree,
                                expr_err, sizeof(expr_err)) != EXPR_OK) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, (size_t)err_cap, "Invalid proof expression: %s", expr_err);
        }
        return false;
    }
    if (!validate_expr_leaf_refs(c, tmp_tree, err_buf, err_cap)) {
        expr_free(tmp_tree);
        return false;
    }
    expr_free(tmp_tree);

    return true;
}
