#ifndef MYSTERYMESH_STATS_H
#define MYSTERYMESH_STATS_H

#include <stdbool.h>
#include <time.h>

typedef struct InvestigationStats {
    int evidence_discovered;
    int playable_evidence_total;
    int suspects_interviewed;
    int total_suspects;
    int questions_asked;
    int contradictions_identified;
    int total_contradictions;
    int valid_connections;
    int incorrect_connection_attempts;
    int hypotheses_created;
    int accusation_attempts;
    int hints_used;
    bool red_herring_explained;
    time_t start_time;
    long duration_seconds;
    bool solved;
} InvestigationStats;

typedef struct InvestigationReport {
    int base_score;
    int evidence_score;
    int contradiction_score;
    int interview_score;
    int red_herring_score;
    int precision_score;
    int penalty_points;
    int total_score;
    const char *rank_title;
} InvestigationReport;

void stats_init(InvestigationStats *st, int playable_evidence_total,
                int total_suspects, int total_contradictions);
long stats_get_elapsed_seconds(const InvestigationStats *st);
void stats_finalize_solved(InvestigationStats *st);
void stats_compute_report(const InvestigationStats *st, InvestigationReport *report_out);

#endif /* MYSTERYMESH_STATS_H */
