#include "deduction.h"

#include <stdio.h>
#include <string.h>

typedef struct LinkEvalContext {
    const Case *c;
    const bool *cited_active;
} LinkEvalContext;

static bool lookup_cited_link_id(const char *token, void *ctx) {
    const LinkEvalContext *eval_ctx = (const LinkEvalContext *)ctx;
    int i;
    if (!eval_ctx || !eval_ctx->c || !eval_ctx->cited_active || !token) {
        return false;
    }
    for (i = 0; i < eval_ctx->c->link_rule_count; ++i) {
        if (eval_ctx->c->link_rules[i].id &&
            strcmp(eval_ctx->c->link_rules[i].id, token) == 0) {
            return eval_ctx->cited_active[i];
        }
    }
    return false;
}

static bool pair_matches_unordered(const char *a1, const char *b1,
                                   const char *a2, const char *b2) {
    if (!a1 || !b1 || !a2 || !b2) {
        return false;
    }
    return (strcmp(a1, a2) == 0 && strcmp(b1, b2) == 0) ||
           (strcmp(a1, b2) == 0 && strcmp(b1, a2) == 0);
}

static int find_evidence_index_by_id(const Case *c, const char *id) {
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

void deduction_recompute_candidates(const Case *c,
                                    const bool active_links[MM_MAX_LINKS],
                                    SuspectSet *out_candidates) {
    int i;
    if (!c || !out_candidates) {
        return;
    }
    suspect_set_init_all(out_candidates, c->suspect_count);
    if (!active_links) {
        return;
    }
    for (i = 0; i < c->link_rule_count; ++i) {
        if (active_links[i] && c->link_rules[i].constrains_suspects) {
            suspect_set_intersect(out_candidates, &c->link_rules[i].matching_suspects);
        }
    }
}

int deduction_find_matching_rule(const Case *c, const char *ev_a_id,
                                 const char *ev_b_id, const char *relation) {
    int i;
    if (!c || !ev_a_id || !ev_b_id || !relation) {
        return -1;
    }
    for (i = 0; i < c->link_rule_count; ++i) {
        const LinkRule *rule = &c->link_rules[i];
        if (pair_matches_unordered(ev_a_id, ev_b_id,
                                   rule->evidence_a_id, rule->evidence_b_id) &&
            strcmp(relation, rule->relation_label) == 0) {
            return i;
        }
    }
    return -1;
}

const char *deduction_get_mismatch_hint(const Case *c, const char *ev_a_id,
                                        const char *ev_b_id, const char *relation) {
    int i;
    if (!c || !ev_a_id || !ev_b_id || !relation) {
        return "Invalid link parameters.";
    }

    for (i = 0; i < c->pair_hint_count; ++i) {
        const PairHint *ph = &c->pair_hints[i];
        if (pair_matches_unordered(ev_a_id, ev_b_id,
                                   ph->evidence_a_id, ph->evidence_b_id)) {
            if (!ph->relation_label || strcmp(ph->relation_label, relation) == 0) {
                return ph->hint;
            }
        }
    }

    for (i = 0; i < c->link_rule_count; ++i) {
        const LinkRule *rule = &c->link_rules[i];
        if (pair_matches_unordered(ev_a_id, ev_b_id,
                                   rule->evidence_a_id, rule->evidence_b_id)) {
            return "That relationship label does not accurately describe what those two records establish together.";
        }
    }

    return "Those two cards do not form a direct deduction under that relationship.";
}

static void format_incomplete_proof_message(const Case *c,
                                            const bool cited_active[MM_MAX_LINKS],
                                            int cited_count,
                                            char *buf,
                                            size_t buf_cap) {
    int i;
    char covered[256];
    size_t pos = 0;
    const char *missing_hint = NULL;

    if (cited_count == 0) {
        snprintf(buf, buf_cap,
                 "Incomplete proof: no validated connections were cited.");
        return;
    }

    covered[0] = '\0';
    for (i = 0; i < c->link_rule_count; ++i) {
        if (cited_active[i] && c->link_rules[i].category) {
            int written = snprintf(covered + pos, sizeof(covered) - pos,
                                   "%s%s", (pos > 0 ? ", " : ""),
                                   c->link_rules[i].category);
            if (written > 0 && pos + (size_t)written < sizeof(covered)) {
                pos += (size_t)written;
            }
        } else if (!cited_active[i] && c->link_rules[i].constrains_suspects &&
                   !missing_hint && c->link_rules[i].missing_hint) {
            missing_hint = c->link_rules[i].missing_hint;
        }
    }

    if (covered[0] != '\0' && missing_hint) {
        snprintf(buf, buf_cap,
                 "Incomplete proof: your cited links cover [%s], but you still have not established %s.",
                 covered, missing_hint);
    } else if (missing_hint) {
        snprintf(buf, buf_cap,
                 "Incomplete proof: you still need to establish %s.",
                 missing_hint);
    } else {
        snprintf(buf, buf_cap,
                 "Incomplete proof: your cited links do not yet satisfy the case proof requirements.");
    }
}

void deduction_evaluate_verdict(const Case *c,
                                const ExprNode *proof_tree,
                                const bool accepted_links[MM_MAX_LINKS],
                                int accused_suspect_index,
                                int method_index,
                                const int *cited_rule_indices,
                                int cited_count,
                                VerdictResult *result_out) {
    bool cited_active[MM_MAX_LINKS];
    LinkEvalContext eval_ctx;
    int i;
    int sole_candidate;

    if (!result_out) {
        return;
    }
    memset(result_out, 0, sizeof(*result_out));
    result_out->epilogue_evidence_index = -1;
    result_out->walkthrough = NULL;

    if (!c || !proof_tree || !accepted_links) {
        result_out->status = VERDICT_ERR_INVALID_INPUT;
        snprintf(result_out->message, sizeof(result_out->message),
                 "Internal verdict error: missing case, proof tree, or link state.");
        return;
    }

    suspect_set_init_all(&result_out->remaining_candidates, c->suspect_count);

    if (accused_suspect_index < 0 || accused_suspect_index >= c->suspect_count) {
        result_out->status = VERDICT_ERR_INVALID_INPUT;
        snprintf(result_out->message, sizeof(result_out->message),
                 "Invalid suspect selection.");
        return;
    }

    if (method_index < 0 || method_index >= c->method_count) {
        result_out->status = VERDICT_ERR_INVALID_INPUT;
        snprintf(result_out->message, sizeof(result_out->message),
                 "Invalid method selection.");
        return;
    }

    if (cited_count < 0 || (cited_count > 0 && !cited_rule_indices)) {
        result_out->status = VERDICT_ERR_INVALID_INPUT;
        snprintf(result_out->message, sizeof(result_out->message),
                 "Invalid cited link list.");
        return;
    }

    for (i = 0; i < MM_MAX_LINKS; ++i) {
        cited_active[i] = false;
    }

    for (i = 0; i < cited_count; ++i) {
        int idx = cited_rule_indices[i];
        if (idx < 0 || idx >= c->link_rule_count) {
            result_out->status = VERDICT_ERR_INVALID_INPUT;
            snprintf(result_out->message, sizeof(result_out->message),
                     "Cited link index is out of range.");
            return;
        }
        if (!accepted_links[idx]) {
            result_out->status = VERDICT_ERR_UNVALIDATED_LINK;
            snprintf(result_out->message, sizeof(result_out->message),
                     "You cited link %s, which has not been validated on your board.",
                     c->link_rules[idx].id ? c->link_rules[idx].id : "?");
            return;
        }
        cited_active[idx] = true;
    }

    /* Evaluate binary expression tree in postorder against cited links. */
    eval_ctx.c = c;
    eval_ctx.cited_active = cited_active;
    result_out->proof_satisfied = expr_evaluate_postorder(
        proof_tree, lookup_cited_link_id, &eval_ctx, &result_out->eval_trace);

    /* Intersect suspect sets for cited constraining links. */
    deduction_recompute_candidates(c, cited_active, &result_out->remaining_candidates);

    if (!result_out->proof_satisfied) {
        result_out->status = VERDICT_INCOMPLETE_PROOF;
        format_incomplete_proof_message(c, cited_active, cited_count,
                                        result_out->message, sizeof(result_out->message));
        return;
    }

    if (result_out->remaining_candidates.count == 0) {
        result_out->status = VERDICT_CONTRADICTORY;
        snprintf(result_out->message, sizeof(result_out->message),
                 "Contradictory proof: 0 suspects remain consistent with your cited links.");
        return;
    }

    if (result_out->remaining_candidates.count > 1) {
        result_out->status = VERDICT_INSUFFICIENT_PROOF;
        snprintf(result_out->message, sizeof(result_out->message),
                 "Insufficient proof: %d suspects still remain consistent with your cited links.",
                 result_out->remaining_candidates.count);
        return;
    }

    sole_candidate = suspect_set_first_index(&result_out->remaining_candidates);
    if (sole_candidate != accused_suspect_index) {
        result_out->status = VERDICT_WRONG_SUSPECT;
        snprintf(result_out->message, sizeof(result_out->message),
                 "Accused suspect '%s' is ruled out by the evidence links you cited.",
                 c->suspects[accused_suspect_index].name);
        return;
    }

    if (!c->methods[method_index].is_correct) {
        result_out->status = VERDICT_WRONG_METHOD;
        snprintf(result_out->message, sizeof(result_out->message),
                 "Your suspect fits the evidence, but '%s' does not explain the physical records.",
                 c->methods[method_index].name);
        return;
    }

    result_out->status = VERDICT_SOLVED;
    result_out->epilogue_evidence_index =
        find_evidence_index_by_id(c, c->epilogue_evidence_id);
    result_out->walkthrough = c->solved_walkthrough;
    snprintf(result_out->message, sizeof(result_out->message),
             "Verdict accepted! %s acted alone using '%s'. Case solved.",
             c->suspects[sole_candidate].name,
             c->methods[method_index].name);
}

const char *verdict_status_string(VerdictStatus status) {
    switch (status) {
        case VERDICT_SOLVED:              return "SOLVED";
        case VERDICT_INCOMPLETE_PROOF:    return "INCOMPLETE_PROOF";
        case VERDICT_INSUFFICIENT_PROOF:  return "INSUFFICIENT_PROOF";
        case VERDICT_CONTRADICTORY:       return "CONTRADICTORY";
        case VERDICT_WRONG_SUSPECT:       return "WRONG_SUSPECT";
        case VERDICT_WRONG_METHOD:        return "WRONG_METHOD";
        case VERDICT_ERR_UNVALIDATED_LINK:return "UNVALIDATED_LINK";
        case VERDICT_ERR_INVALID_INPUT:   return "INVALID_INPUT";
        default:                          return "UNKNOWN";
    }
}
