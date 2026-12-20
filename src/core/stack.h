#ifndef MYSTERYMESH_STACK_H
#define MYSTERYMESH_STACK_H

#include <stdbool.h>

#define MM_STACK_MAX_CAPACITY 64

typedef enum StackStatus {
    STACK_OK = 0,
    STACK_ERR_INVALID = -1,
    STACK_ERR_OVERFLOW = -2,
    STACK_ERR_UNDERFLOW = -3
} StackStatus;

typedef struct HistoryEntry {
    int link_rule_index;
    char link_id[16];
    char evidence_a_id[16];
    char evidence_b_id[16];
    char relation[32];
} HistoryEntry;

typedef struct HistoryStack {
    HistoryEntry items[MM_STACK_MAX_CAPACITY];
    int top;      /* -1 when empty */
    int capacity; /* Configured max capacity <= MM_STACK_MAX_CAPACITY */
} HistoryStack;

bool stack_init(HistoryStack *s, int capacity);
void stack_clear(HistoryStack *s);
bool stack_is_empty(const HistoryStack *s);
bool stack_is_full(const HistoryStack *s);
int stack_size(const HistoryStack *s);
StackStatus stack_push(HistoryStack *s, HistoryEntry entry);
StackStatus stack_pop(HistoryStack *s, HistoryEntry *out);
StackStatus stack_peek(const HistoryStack *s, HistoryEntry *out);
const char *stack_status_string(StackStatus status);

#endif /* MYSTERYMESH_STACK_H */
