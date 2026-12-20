#ifndef MYSTERYMESH_CASE_MODEL_H
#define MYSTERYMESH_CASE_MODEL_H

#include <stdbool.h>

#define MM_MAX_SUSPECTS         16
#define MM_MAX_LOCATIONS        16
#define MM_MAX_LOCATION_ACTIONS 16
#define MM_MAX_EVIDENCE         64
#define MM_MAX_RELATIONS        8
#define MM_MAX_LINKS            32
#define MM_MAX_METHODS          8
#define MM_MAX_PAIR_HINTS       16
#define MM_MAX_DIALOGUE_NODES   64
#define MM_MAX_DIALOGUE_CHOICES 6
#define MM_MAX_CONTRADICTIONS   16
#define MM_MAX_CASE_HINTS       16

typedef struct Suspect {
    const char *id;
    const char *name;
    const char *role;
    const char *statement;
    const char *background;
    const char *alibi_summary;
    const char *dialogue_root_id;
} Suspect;

typedef struct Location {
    const char *id;
    const char *name;
    const char *description;
} Location;

typedef struct LocationAction {
    const char *id;
    int location_index;
    const char *label;
    const char *result_text;
} LocationAction;

typedef struct Evidence {
    const char *id;
    int location_index;
    const char *title;
    const char *text;
    bool is_epilogue;
    bool requires_unlock;
    const char *unlock_action_id;
    const char *locked_hint;
} Evidence;

typedef struct SuspectSet {
    bool members[MM_MAX_SUSPECTS];
    int count;
    int total_suspects;
} SuspectSet;

typedef struct LinkRule {
    const char *id;
    const char *evidence_a_id;
    const char *evidence_b_id;
    const char *relation_label;
    bool constrains_suspects;
    bool connect_incident_to_a;
    SuspectSet matching_suspects;
    const char *category;
    const char *consequence;
    const char *missing_hint;
} LinkRule;

typedef struct MethodChoice {
    const char *id;
    const char *name;
    const char *description;
    bool is_correct;
} MethodChoice;

typedef struct PairHint {
    const char *evidence_a_id;
    const char *evidence_b_id;
    const char *relation_label; /* NULL matches any relation for this pair */
    const char *hint;
} PairHint;

typedef enum DialogueConditionType {
    DCOND_NONE = 0,
    DCOND_EVIDENCE_DISCOVERED = 1,
    DCOND_NODE_VISITED = 2,
    DCOND_CONTRADICTION_FOUND = 3,
    DCOND_LINK_ACCEPTED = 4
} DialogueConditionType;

typedef struct DialogueChoice {
    const char *label;
    const char *next_node_id;
    DialogueConditionType condition_type;
    const char *condition_target_id;
    const char *locked_hint;
} DialogueChoice;

typedef struct DialogueNode {
    const char *id;
    const char *suspect_id;
    const char *speaker_line;
    const char *finding_note;
    bool is_confrontation_node;
    DialogueChoice choices[MM_MAX_DIALOGUE_CHOICES];
    int choice_count;
} DialogueNode;

typedef struct ContradictionRule {
    const char *id;
    const char *suspect_id;
    const char *claim_node_id;
    const char *claim_summary;
    const char *evidence_id;
    const char *unlock_node_id;
    const char *finding_text;
} ContradictionRule;

typedef struct CaseHint {
    const char *required_link_id; /* Hint shown if this link is not yet accepted, or NULL */
    const char *text;
} CaseHint;

typedef struct CaseStringPool CaseStringPool;

typedef struct Case {
    const char *id;
    const char *title;
    const char *incident_label;
    const char *difficulty;
    const char *estimated_duration;
    const char *briefing;
    const char *rules_text;
    const char *glossary_text;

    Location locations[MM_MAX_LOCATIONS];
    int location_count;

    LocationAction location_actions[MM_MAX_LOCATION_ACTIONS];
    int location_action_count;

    Suspect suspects[MM_MAX_SUSPECTS];
    int suspect_count;

    Evidence evidence[MM_MAX_EVIDENCE];
    int evidence_count;

    const char *relation_labels[MM_MAX_RELATIONS];
    int relation_count;

    LinkRule link_rules[MM_MAX_LINKS];
    int link_rule_count;

    MethodChoice methods[MM_MAX_METHODS];
    int method_count;

    PairHint pair_hints[MM_MAX_PAIR_HINTS];
    int pair_hint_count;

    DialogueNode dialogue_nodes[MM_MAX_DIALOGUE_NODES];
    int dialogue_node_count;

    ContradictionRule contradictions[MM_MAX_CONTRADICTIONS];
    int contradiction_count;

    CaseHint hints[MM_MAX_CASE_HINTS];
    int hint_count;

    const char *postfix_proof_expr;
    const char *epilogue_evidence_id;
    const char *solved_walkthrough;

    /* NULL for static compiled fixtures; non-NULL for dynamically loaded cases. */
    CaseStringPool *owned_pool;
} Case;

/* SuspectSet helper operations used by deduction and case definition. */
void suspect_set_init_empty(SuspectSet *set, int total_suspects);
void suspect_set_init_all(SuspectSet *set, int total_suspects);
void suspect_set_add(SuspectSet *set, int suspect_index);
void suspect_set_intersect(SuspectSet *dest, const SuspectSet *src);
bool suspect_set_contains(const SuspectSet *set, int suspect_index);
int suspect_set_first_index(const SuspectSet *set);

/* Comprehensive structural validation before starting a case. */
bool case_validate(const Case *c, char *err_buf, int err_cap);

#endif /* MYSTERYMESH_CASE_MODEL_H */
