#ifndef MYSTERYMESH_DIALOGUE_H
#define MYSTERYMESH_DIALOGUE_H

#include "case_model.h"

#include <stdbool.h>

typedef struct DialogueState {
    bool node_visited[MM_MAX_DIALOGUE_NODES];
    bool suspect_interviewed[MM_MAX_SUSPECTS];
    bool suspect_confronted[MM_MAX_SUSPECTS];
    int suspect_active_root[MM_MAX_SUSPECTS];
    bool contradiction_found[MM_MAX_CONTRADICTIONS];
} DialogueState;

typedef struct DialogueStepResult {
    bool success;
    bool locked;
    int next_node_index;
    bool newly_visited;
    char message[256];
} DialogueStepResult;

typedef struct ContradictionResult {
    bool matched;
    bool newly_discovered;
    int contradiction_index;
    const char *contradiction_id;
    int unlocked_node_index;
    const char *finding_text;
    char message[320];
} ContradictionResult;

void dialogue_state_init(DialogueState *ds, const Case *c);
int dialogue_find_node_index(const Case *c, const char *node_id);

bool dialogue_is_choice_unlocked(const Case *c,
                                 const DialogueState *ds,
                                 const bool evidence_discovered[MM_MAX_EVIDENCE],
                                 const bool link_accepted[MM_MAX_LINKS],
                                 const DialogueChoice *choice);

bool dialogue_visit_node(const Case *c, DialogueState *ds,
                         int suspect_idx, int node_idx,
                         bool *newly_interviewed_out,
                         bool *newly_visited_out);

bool dialogue_choose(const Case *c, DialogueState *ds,
                     const bool evidence_discovered[MM_MAX_EVIDENCE],
                     const bool link_accepted[MM_MAX_LINKS],
                     int current_node_idx, int choice_index,
                     DialogueStepResult *out);

bool dialogue_present_evidence(const Case *c, DialogueState *ds,
                               int suspect_idx, int current_node_idx,
                               const char *ev_id, bool ev_discovered,
                               ContradictionResult *out);

bool dialogue_check_contradiction(const Case *c, DialogueState *ds,
                                  int suspect_idx, const char *claim_node_id,
                                  const char *ev_id, bool ev_discovered,
                                  ContradictionResult *out);

#endif /* MYSTERYMESH_DIALOGUE_H */
