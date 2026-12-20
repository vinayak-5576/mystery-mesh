#include "hypothesis.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void hypothesis_board_init(HypothesisBoard *hb) {
    if (!hb) {
        return;
    }
    hb->head = NULL;
    hb->next_id = 1;
    hb->count = 0;
}

void hypothesis_board_free(HypothesisBoard *hb) {
    Hypothesis *cur;
    if (!hb) {
        return;
    }
    cur = hb->head;
    while (cur != NULL) {
        Hypothesis *next = cur->next;
        free(cur);
        cur = next;
    }
    hb->head = NULL;
    hb->next_id = 1;
    hb->count = 0;
}

bool hypothesis_add(HypothesisBoard *hb, const char *evidence_id,
                    const char *suspect_id, const char *note,
                    Hypothesis *out_copy) {
    Hypothesis *node;
    if (!hb || !evidence_id || evidence_id[0] == '\0' ||
        !suspect_id || suspect_id[0] == '\0') {
        return false;
    }

    node = (Hypothesis *)malloc(sizeof(Hypothesis));
    if (!node) {
        return false;
    }

    node->id = hb->next_id++;
    snprintf(node->evidence_id, MM_HYPOTHESIS_ID_MAX, "%s", evidence_id);
    snprintf(node->suspect_id, MM_HYPOTHESIS_ID_MAX, "%s", suspect_id);
    snprintf(node->note, MM_HYPOTHESIS_NOTE_MAX, "%s",
             (note && note[0] != '\0') ? note : "Tentative suspect association");
    node->next = NULL;

    /* Append at tail to preserve chronological order. */
    if (!hb->head) {
        hb->head = node;
    } else {
        Hypothesis *cur = hb->head;
        while (cur->next != NULL) {
            cur = cur->next;
        }
        cur->next = node;
    }
    hb->count++;

    if (out_copy) {
        *out_copy = *node;
        out_copy->next = NULL;
    }
    return true;
}

bool hypothesis_remove(HypothesisBoard *hb, int id) {
    Hypothesis *cur;
    Hypothesis *prev = NULL;
    if (!hb || id <= 0) {
        return false;
    }
    cur = hb->head;
    while (cur != NULL) {
        if (cur->id == id) {
            if (!prev) {
                hb->head = cur->next;
            } else {
                prev->next = cur->next;
            }
            free(cur);
            if (hb->count > 0) {
                hb->count--;
            }
            return true;
        }
        prev = cur;
        cur = cur->next;
    }
    return false;
}

int hypothesis_count(const HypothesisBoard *hb) {
    if (!hb) {
        return 0;
    }
    return hb->count;
}
