#ifndef MYSTERYMESH_DEDUCTION_H
#define MYSTERYMESH_DEDUCTION_H

#include "case_model.h"
#include "expression.h"

#include <stdbool.h>

typedef enum VerdictStatus {
    VERDICT_SOLVED = 0,
    VERDICT_INCOMPLETE_PROOF = 1,
    VERDICT_INSUFFICIENT_PROOF = 2,
    VERDICT_CONTRADICTORY = 3,
    VERDICT_WRONG_SUSPECT = 4,
    VERDICT_WRONG_METHOD = 5,
    VERDICT_ERR_UNVALIDATED_LINK = 6,
    VERDICT_ERR_INVALID_INPUT = 7
} VerdictStatus;

typedef struct VerdictResult {
    VerdictStatus status;
    bool proof_satisfied;
    SuspectSet remaining_candidates;
    ExprEvalTrace eval_trace;
    int epilogue_evidence_index; /* -1 unless VERDICT_SOLVED */
    const char *walkthrough;     /* NULL unless VERDICT_SOLVED */
    char message[512];
} VerdictResult;

/* Intersect suspect sets of all active constraining link rules. */
void deduction_recompute_candidates(const Case *c,
                                    const bool active_links[MM_MAX_LINKS],
                                    SuspectSet *out_candidates);

/* Match two evidence IDs (either order) + relation label to a LinkRule index, or -1. */
int deduction_find_matching_rule(const Case *c, const char *ev_a_id,
                                 const char *ev_b_id, const char *relation);

/* Return a non-spoiling explanation for an invalid pair/relation attempt. */
const char *deduction_get_mismatch_hint(const Case *c, const char *ev_a_id,
                                        const char *ev_b_id, const char *relation);

/* Evaluate proof expression tree, suspect intersection, accused suspect, and method. */
void deduction_evaluate_verdict(const Case *c,
                                const ExprNode *proof_tree,
                                const bool accepted_links[MM_MAX_LINKS],
                                int accused_suspect_index,
                                int method_index,
                                const int *cited_rule_indices,
                                int cited_count,
                                VerdictResult *result_out);

const char *verdict_status_string(VerdictStatus status);

#endif /* MYSTERYMESH_DEDUCTION_H */
