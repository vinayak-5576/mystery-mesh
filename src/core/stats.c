#include "stats.h"

#include <string.h>

void stats_init(InvestigationStats *st, int playable_evidence_total,
                int total_suspects, int total_contradictions) {
    if (!st) {
        return;
    }
    memset(st, 0, sizeof(*st));
    st->playable_evidence_total = playable_evidence_total;
    st->total_suspects = total_suspects;
    st->total_contradictions = total_contradictions;
    st->start_time = time(NULL);
    st->duration_seconds = 0;
    st->solved = false;
}

long stats_get_elapsed_seconds(const InvestigationStats *st) {
    time_t now;
    double diff;
    if (!st) {
        return 0;
    }
    if (st->solved) {
        return st->duration_seconds;
    }
    now = time(NULL);
    diff = difftime(now, st->start_time);
    return (diff < 0.0) ? 0L : (long)diff;
}

void stats_finalize_solved(InvestigationStats *st) {
    if (!st || st->solved) {
        return;
    }
    st->duration_seconds = stats_get_elapsed_seconds(st);
    st->solved = true;
}

void stats_compute_report(const InvestigationStats *st, InvestigationReport *report_out) {
    int raw_total;
    int extra_accusations;
    if (!report_out) {
        return;
    }
    memset(report_out, 0, sizeof(*report_out));
    if (!st) {
        report_out->rank_title = "Apprentice Sleuth";
        return;
    }

    report_out->base_score = st->solved ? 40 : 0;

    if (st->playable_evidence_total > 0) {
        int ev_capped = (st->evidence_discovered > st->playable_evidence_total)
                            ? st->playable_evidence_total
                            : st->evidence_discovered;
        report_out->evidence_score = (ev_capped * 20) / st->playable_evidence_total;
    }

    /* Up to 15 pts for uncovering >= 3 contradictions (5 pts each). */
    report_out->contradiction_score = st->contradictions_identified * 5;
    if (report_out->contradiction_score > 15) {
        report_out->contradiction_score = 15;
    }

    /* Up to 12 pts for interviewing suspects (3 pts each, capped at 12). */
    report_out->interview_score = st->suspects_interviewed * 3;
    if (report_out->interview_score > 12) {
        report_out->interview_score = 12;
    }

    /* +8 pts for resolving misleading evidence (e.g. Link E explaining the scarf). */
    report_out->red_herring_score = st->red_herring_explained ? 8 : 0;

    /* +5 precision bonus when solved cleanly, minus transparent penalties for extra errors/hints. */
    extra_accusations = (st->accusation_attempts > 1) ? (st->accusation_attempts - 1) : 0;
    report_out->precision_score = (st->solved && st->incorrect_connection_attempts == 0 &&
                                   extra_accusations == 0 && st->hints_used == 0)
                                      ? 5
                                      : 0;
    report_out->penalty_points =
        st->incorrect_connection_attempts + (extra_accusations * 3) + (st->hints_used * 2);

    raw_total = report_out->base_score +
                report_out->evidence_score +
                report_out->contradiction_score +
                report_out->interview_score +
                report_out->red_herring_score +
                report_out->precision_score -
                report_out->penalty_points;

    if (raw_total < 0) {
        raw_total = 0;
    }
    if (raw_total > 100) {
        raw_total = 100;
    }
    report_out->total_score = raw_total;

    if (raw_total >= 90) {
        report_out->rank_title = "Master Detective";
    } else if (raw_total >= 75) {
        report_out->rank_title = "Senior Investigator";
    } else if (raw_total >= 60) {
        report_out->rank_title = "Field Detective";
    } else {
        report_out->rank_title = "Apprentice Sleuth";
    }
}
