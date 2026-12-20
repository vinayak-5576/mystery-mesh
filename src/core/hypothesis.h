#ifndef MYSTERYMESH_HYPOTHESIS_H
#define MYSTERYMESH_HYPOTHESIS_H

#include <stdbool.h>

#define MM_HYPOTHESIS_ID_MAX   16
#define MM_HYPOTHESIS_NOTE_MAX 160

/* Singly linked node storing a tentative, unverified player theory. */
typedef struct Hypothesis {
    int id;
    char evidence_id[MM_HYPOTHESIS_ID_MAX];
    char suspect_id[MM_HYPOTHESIS_ID_MAX];
    char note[MM_HYPOTHESIS_NOTE_MAX];
    struct Hypothesis *next;
} Hypothesis;

typedef struct HypothesisBoard {
    Hypothesis *head;
    int next_id;
    int count;
} HypothesisBoard;

void hypothesis_board_init(HypothesisBoard *hb);
void hypothesis_board_free(HypothesisBoard *hb);

bool hypothesis_add(HypothesisBoard *hb, const char *evidence_id,
                    const char *suspect_id, const char *note,
                    Hypothesis *out_copy);
bool hypothesis_remove(HypothesisBoard *hb, int id);
int hypothesis_count(const HypothesisBoard *hb);

#endif /* MYSTERYMESH_HYPOTHESIS_H */
