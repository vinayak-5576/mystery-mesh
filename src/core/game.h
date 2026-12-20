#ifndef MYSTERYMESH_GAME_H
#define MYSTERYMESH_GAME_H

#include "bfs.h"
#include "case_model.h"
#include "deduction.h"
#include "dfs.h"
#include "dialogue.h"
#include "expression.h"
#include "graph.h"
#include "hash.h"
#include "hypothesis.h"
#include "stack.h"
#include "stats.h"

#include <stdbool.h>

typedef enum GameMode {
    GAME_MODE_PLAYER = 0,
    GAME_MODE_DSA_LAB = 1
} GameMode;

/* Value-only snapshot used by What-if Analysis (no pointers / no shallow copies). */
typedef struct SolvedSnapshot {
    bool link_accepted[MM_MAX_LINKS];
    HistoryStack history_stack;
    bool evidence_discovered[MM_MAX_EVIDENCE];
    bool action_completed[MM_MAX_LOCATION_ACTIONS];
    DialogueState dialogue;
    InvestigationStats stats;
} SolvedSnapshot;

typedef struct WhatIfState {
    bool active;
    SolvedSnapshot snapshot;
} WhatIfState;

typedef struct GameState {
    const Case *case_data;
    GameMode mode;

    HashTable id_table;
    ExprNode *proof_tree;
    HistoryStack history_stack;
    Graph graph;

    DialogueState dialogue;
    HypothesisBoard hypotheses;
    InvestigationStats stats;

    bool evidence_discovered[MM_MAX_EVIDENCE];
    bool action_completed[MM_MAX_LOCATION_ACTIONS];
    bool link_accepted[MM_MAX_LINKS];
    SuspectSet current_candidates;
    bool solved;
    int accusation_attempts;
    int solved_suspect_index;
    int solved_method_index;
    int solved_epilogue_index;
    int solved_cited_links[MM_MAX_LINKS];
    int solved_cited_count;

    WhatIfState whatif;

    /* Most recent algorithm traces for DSA Lab inspection */
    bool has_last_hash_trace;
    HashProbeTrace last_hash_trace;
    bool has_last_eval_trace;
    ExprEvalTrace last_eval_trace;
    bool has_last_bfs;
    BFSResult last_bfs;
    bool has_last_dfs;
    DFSTrace last_dfs;
} GameState;

typedef struct InspectResult {
    bool success;
    bool blocked_by_condition;
    int evidence_index;
    bool newly_discovered;
    HashProbeTrace hash_trace;
    char message[256];
} InspectResult;

typedef struct LocationActionResult {
    bool success;
    int action_index;
    bool newly_completed;
    char message[256];
} LocationActionResult;

typedef struct ConnectResult {
    bool accepted;
    int rule_index;
    const char *link_id;
    const char *consequence;
    HashProbeTrace hash_trace_a;
    HashProbeTrace hash_trace_b;
    ExprEvalTrace eval_trace;
    bool proof_currently_satisfied;
    SuspectSet updated_candidates;
    char message[320];
} ConnectResult;

typedef struct UndoResult {
    bool success;
    HistoryEntry popped;
    StackStatus stack_status;
    SuspectSet updated_candidates;
    ExprEvalTrace eval_trace;
    bool proof_currently_satisfied;
    char message[256];
} UndoResult;

typedef struct WhatIfLinkResult {
    bool success;
    int rule_index;
    const char *link_id;
    SuspectSet updated_candidates;
    ExprEvalTrace eval_trace;
    bool proof_currently_satisfied;
    char message[256];
} WhatIfLinkResult;

bool game_init(GameState *gs, const Case *case_data, char *err_buf, int err_cap);
void game_reset(GameState *gs);
void game_free(GameState *gs);

void game_set_mode(GameState *gs, GameMode mode);
GameMode game_get_mode(const GameState *gs);
bool game_shows_dsa_details(const GameState *gs);

bool game_lookup_id(GameState *gs, const char *id, int *kind_out, int *index_out,
                    HashProbeTrace *trace_out);

bool game_is_evidence_accessible(const GameState *gs, int ev_index);
bool game_perform_location_action(GameState *gs, const char *action_id,
                                  LocationActionResult *out);

bool game_inspect_evidence(GameState *gs, const char *ev_id, InspectResult *out);
bool game_connect_evidence(GameState *gs, const char *ev_a_id, const char *ev_b_id,
                           const char *relation, ConnectResult *out);
bool game_undo(GameState *gs, UndoResult *out);
bool game_accuse(GameState *gs, const char *suspect_id, const char *method_id,
                 const char **cited_link_ids, int cited_count, VerdictResult *out);

/* Interrogation & Contradiction API */
int game_start_interrogation(GameState *gs, const char *suspect_id);
bool game_interrogate_choose(GameState *gs, int current_node_idx, int choice_index,
                             DialogueStepResult *out);
bool game_interrogate_present_evidence(GameState *gs, const char *suspect_id,
                                       int current_node_idx, const char *ev_id,
                                       ContradictionResult *out);
bool game_check_contradiction(GameState *gs, const char *suspect_id,
                              const char *claim_node_id, const char *ev_id,
                              ContradictionResult *out);

/* Hypothesis & Hint API (isolated from deductions & graph traversal) */
bool game_create_hypothesis(GameState *gs, const char *ev_id, const char *suspect_id,
                            const char *note, Hypothesis *out_copy,
                            char *err_buf, size_t err_cap);
bool game_remove_hypothesis(GameState *gs, int hypothesis_id, char *err_buf, size_t err_cap);
bool game_request_hint(GameState *gs, char *hint_buf, size_t hint_cap);
void game_get_report(const GameState *gs, InvestigationReport *report_out);

/* Graph & Traversal API */
bool game_rebuild_graph(GameState *gs);
BFSStatus game_find_shortest_path(GameState *gs, const char *src_id,
                                  const char *dst_id, BFSResult *out);
DFSStatus game_dfs_from(GameState *gs, const char *start_id, DFSTrace *out);
bool game_find_components(GameState *gs, DFSComponentsResult *out);

/* Post-solution What-if Analysis API */
bool game_enter_whatif(GameState *gs, char *msg_buf, size_t msg_cap);
bool game_whatif_remove_link(GameState *gs, const char *link_id, WhatIfLinkResult *out);
bool game_whatif_restore_link(GameState *gs, const char *link_id, WhatIfLinkResult *out);
bool game_exit_whatif(GameState *gs, char *msg_buf, size_t msg_cap);

bool game_is_proof_satisfied_now(GameState *gs, ExprEvalTrace *trace_out);
int game_count_discovered_evidence(const GameState *gs);
int game_count_accepted_links(const GameState *gs);

#endif /* MYSTERYMESH_GAME_H */
