#include "dialogue.h"

#include <stdio.h>
#include <string.h>

int dialogue_find_node_index(const Case *c, const char *node_id) {
    int i;
    if (!c || !node_id) {
        return -1;
    }
    for (i = 0; i < c->dialogue_node_count; ++i) {
        if (c->dialogue_nodes[i].id && strcmp(c->dialogue_nodes[i].id, node_id) == 0) {
            return i;
        }
    }
    return -1;
}

static int find_contradiction_index(const Case *c, const char *id) {
    int i;
    if (!c || !id) {
        return -1;
    }
    for (i = 0; i < c->contradiction_count; ++i) {
        if (c->contradictions[i].id && strcmp(c->contradictions[i].id, id) == 0) {
            return i;
        }
    }
    return -1;
}

static int find_evidence_index(const Case *c, const char *id) {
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

static int find_link_index(const Case *c, const char *id) {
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

void dialogue_state_init(DialogueState *ds, const Case *c) {
    int i;
    if (!ds) {
        return;
    }
    memset(ds, 0, sizeof(*ds));
    for (i = 0; i < MM_MAX_SUSPECTS; ++i) {
        ds->suspect_active_root[i] = -1;
    }
    if (!c) {
        return;
    }
    for (i = 0; i < c->suspect_count; ++i) {
        ds->suspect_active_root[i] =
            dialogue_find_node_index(c, c->suspects[i].dialogue_root_id);
    }
}

bool dialogue_is_choice_unlocked(const Case *c,
                                 const DialogueState *ds,
                                 const bool evidence_discovered[MM_MAX_EVIDENCE],
                                 const bool link_accepted[MM_MAX_LINKS],
                                 const DialogueChoice *choice) {
    int idx;
    if (!c || !ds || !choice) {
        return false;
    }
    switch (choice->condition_type) {
        case DCOND_NONE:
            return true;
        case DCOND_EVIDENCE_DISCOVERED:
            idx = find_evidence_index(c, choice->condition_target_id);
            return idx >= 0 && evidence_discovered && evidence_discovered[idx];
        case DCOND_NODE_VISITED:
            idx = dialogue_find_node_index(c, choice->condition_target_id);
            return idx >= 0 && ds->node_visited[idx];
        case DCOND_CONTRADICTION_FOUND:
            idx = find_contradiction_index(c, choice->condition_target_id);
            return idx >= 0 && ds->contradiction_found[idx];
        case DCOND_LINK_ACCEPTED:
            idx = find_link_index(c, choice->condition_target_id);
            return idx >= 0 && link_accepted && link_accepted[idx];
        default:
            return false;
    }
}

bool dialogue_visit_node(const Case *c, DialogueState *ds,
                         int suspect_idx, int node_idx,
                         bool *newly_interviewed_out,
                         bool *newly_visited_out) {
    if (newly_interviewed_out) {
        *newly_interviewed_out = false;
    }
    if (newly_visited_out) {
        *newly_visited_out = false;
    }
    if (!c || !ds || suspect_idx < 0 || suspect_idx >= c->suspect_count ||
        node_idx < 0 || node_idx >= c->dialogue_node_count) {
        return false;
    }
    if (!ds->suspect_interviewed[suspect_idx]) {
        ds->suspect_interviewed[suspect_idx] = true;
        if (newly_interviewed_out) {
            *newly_interviewed_out = true;
        }
    }
    if (!ds->node_visited[node_idx]) {
        ds->node_visited[node_idx] = true;
        if (newly_visited_out) {
            *newly_visited_out = true;
        }
    }
    return true;
}

bool dialogue_choose(const Case *c, DialogueState *ds,
                     const bool evidence_discovered[MM_MAX_EVIDENCE],
                     const bool link_accepted[MM_MAX_LINKS],
                     int current_node_idx, int choice_index,
                     DialogueStepResult *out) {
    const DialogueNode *cur;
    const DialogueChoice *ch;
    int next_idx;
    int suspect_idx = -1;
    int i;

    if (out) {
        memset(out, 0, sizeof(*out));
        out->next_node_index = -1;
    }
    if (!c || !ds || current_node_idx < 0 || current_node_idx >= c->dialogue_node_count) {
        if (out) {
            snprintf(out->message, sizeof(out->message), "Invalid dialogue node.");
        }
        return false;
    }

    cur = &c->dialogue_nodes[current_node_idx];
    if (choice_index < 0 || choice_index >= cur->choice_count) {
        if (out) {
            snprintf(out->message, sizeof(out->message), "Invalid dialogue choice.");
        }
        return false;
    }

    ch = &cur->choices[choice_index];
    if (!dialogue_is_choice_unlocked(c, ds, evidence_discovered, link_accepted, ch)) {
        if (out) {
            out->locked = true;
            snprintf(out->message, sizeof(out->message), "%s",
                     ch->locked_hint ? ch->locked_hint
                                     : "You do not have the required lead or evidence for that question yet.");
        }
        return false;
    }

    next_idx = dialogue_find_node_index(c, ch->next_node_id);
    if (next_idx < 0) {
        if (out) {
            snprintf(out->message, sizeof(out->message), "Dialogue target node missing.");
        }
        return false;
    }

    for (i = 0; i < c->suspect_count; ++i) {
        if (c->suspects[i].id && strcmp(c->suspects[i].id, c->dialogue_nodes[next_idx].suspect_id) == 0) {
            suspect_idx = i;
            break;
        }
    }

    {
        bool newly_visited = false;
        dialogue_visit_node(c, ds, suspect_idx, next_idx, NULL, &newly_visited);
        if (out) {
            out->success = true;
            out->next_node_index = next_idx;
            out->newly_visited = newly_visited;
            snprintf(out->message, sizeof(out->message), "OK");
        }
    }
    return true;
}

static bool apply_contradiction_match(const Case *c, DialogueState *ds,
                                      int suspect_idx, int rule_idx,
                                      ContradictionResult *out) {
    const ContradictionRule *cr = &c->contradictions[rule_idx];
    int unlock_idx = dialogue_find_node_index(c, cr->unlock_node_id);
    bool newly = !ds->contradiction_found[rule_idx];

    ds->contradiction_found[rule_idx] = true;
    ds->suspect_confronted[suspect_idx] = true;
    if (unlock_idx >= 0) {
        ds->node_visited[unlock_idx] = true;
        if (c->dialogue_nodes[unlock_idx].is_confrontation_node) {
            ds->suspect_active_root[suspect_idx] = unlock_idx;
        }
    }

    if (out) {
        out->matched = true;
        out->newly_discovered = newly;
        out->contradiction_index = rule_idx;
        out->contradiction_id = cr->id;
        out->unlocked_node_index = unlock_idx;
        out->finding_text = cr->finding_text;
        snprintf(out->message, sizeof(out->message),
                 "Contradiction [%s] uncovered! %s",
                 cr->id, cr->finding_text);
    }
    return true;
}

bool dialogue_present_evidence(const Case *c, DialogueState *ds,
                               int suspect_idx, int current_node_idx,
                               const char *ev_id, bool ev_discovered,
                               ContradictionResult *out) {
    int i;
    const char *suspect_id;

    if (out) {
        memset(out, 0, sizeof(*out));
        out->contradiction_index = -1;
        out->unlocked_node_index = -1;
    }
    if (!c || !ds || suspect_idx < 0 || suspect_idx >= c->suspect_count || !ev_id) {
        if (out) {
            snprintf(out->message, sizeof(out->message), "Invalid confrontation parameters.");
        }
        return false;
    }
    if (!ev_discovered) {
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "You have not collected evidence '%s' yet.", ev_id);
        }
        return false;
    }

    suspect_id = c->suspects[suspect_idx].id;
    for (i = 0; i < c->contradiction_count; ++i) {
        const ContradictionRule *cr = &c->contradictions[i];
        int claim_idx;
        if (!cr->suspect_id || strcmp(cr->suspect_id, suspect_id) != 0) {
            continue;
        }
        if (!cr->evidence_id || strcmp(cr->evidence_id, ev_id) != 0) {
            continue;
        }
        claim_idx = dialogue_find_node_index(c, cr->claim_node_id);
        if (claim_idx >= 0 && (current_node_idx == claim_idx || ds->node_visited[claim_idx])) {
            return apply_contradiction_match(c, ds, suspect_idx, i, out);
        }
    }

    if (out) {
        snprintf(out->message, sizeof(out->message),
                 "%s looks at [%s] without flinching: \"That does not contradict anything I have told you.\"",
                 c->suspects[suspect_idx].name, ev_id);
    }
    return false;
}

bool dialogue_check_contradiction(const Case *c, DialogueState *ds,
                                  int suspect_idx, const char *claim_node_id,
                                  const char *ev_id, bool ev_discovered,
                                  ContradictionResult *out) {
    int i;
    int claim_idx;
    const char *suspect_id;

    if (out) {
        memset(out, 0, sizeof(*out));
        out->contradiction_index = -1;
        out->unlocked_node_index = -1;
    }
    if (!c || !ds || suspect_idx < 0 || suspect_idx >= c->suspect_count ||
        !claim_node_id || !ev_id) {
        if (out) {
            snprintf(out->message, sizeof(out->message), "Invalid contradiction check input.");
        }
        return false;
    }
    if (!ev_discovered) {
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "Evidence '%s' has not been inspected yet.", ev_id);
        }
        return false;
    }
    claim_idx = dialogue_find_node_index(c, claim_node_id);
    if (claim_idx < 0 || !ds->node_visited[claim_idx]) {
        if (out) {
            snprintf(out->message, sizeof(out->message),
                     "You have not heard that statement during interrogation yet.");
        }
        return false;
    }

    suspect_id = c->suspects[suspect_idx].id;
    for (i = 0; i < c->contradiction_count; ++i) {
        const ContradictionRule *cr = &c->contradictions[i];
        if (strcmp(cr->suspect_id, suspect_id) == 0 &&
            strcmp(cr->claim_node_id, claim_node_id) == 0 &&
            strcmp(cr->evidence_id, ev_id) == 0) {
            return apply_contradiction_match(c, ds, suspect_idx, i, out);
        }
    }

    if (out) {
        snprintf(out->message, sizeof(out->message),
                 "No direct contradiction between that statement and [%s].", ev_id);
    }
    return false;
}
