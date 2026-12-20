#include "stack.h"

#include <string.h>

bool stack_init(HistoryStack *s, int capacity) {
    int i;
    if (!s || capacity <= 0 || capacity > MM_STACK_MAX_CAPACITY) {
        return false;
    }
    s->top = -1;
    s->capacity = capacity;
    for (i = 0; i < MM_STACK_MAX_CAPACITY; ++i) {
        memset(&s->items[i], 0, sizeof(HistoryEntry));
    }
    return true;
}

void stack_clear(HistoryStack *s) {
    if (!s) {
        return;
    }
    s->top = -1;
}

bool stack_is_empty(const HistoryStack *s) {
    if (!s) {
        return true;
    }
    return s->top < 0;
}

bool stack_is_full(const HistoryStack *s) {
    if (!s) {
        return true;
    }
    return s->top >= s->capacity - 1;
}

int stack_size(const HistoryStack *s) {
    if (!s || s->top < 0) {
        return 0;
    }
    return s->top + 1;
}

StackStatus stack_push(HistoryStack *s, HistoryEntry entry) {
    if (!s || s->capacity <= 0 || s->capacity > MM_STACK_MAX_CAPACITY) {
        return STACK_ERR_INVALID;
    }
    if (s->top >= s->capacity - 1) {
        return STACK_ERR_OVERFLOW;
    }
    s->top++;
    s->items[s->top] = entry;
    return STACK_OK;
}

StackStatus stack_pop(HistoryStack *s, HistoryEntry *out) {
    if (!s) {
        return STACK_ERR_INVALID;
    }
    if (s->top < 0) {
        return STACK_ERR_UNDERFLOW;
    }
    if (out) {
        *out = s->items[s->top];
    }
    s->top--;
    return STACK_OK;
}

StackStatus stack_peek(const HistoryStack *s, HistoryEntry *out) {
    if (!s) {
        return STACK_ERR_INVALID;
    }
    if (s->top < 0) {
        return STACK_ERR_UNDERFLOW;
    }
    if (out) {
        *out = s->items[s->top];
    }
    return STACK_OK;
}

const char *stack_status_string(StackStatus status) {
    switch (status) {
        case STACK_OK:            return "OK";
        case STACK_ERR_INVALID:   return "Invalid stack";
        case STACK_ERR_OVERFLOW:  return "Stack overflow";
        case STACK_ERR_UNDERFLOW: return "Stack underflow";
        default:                  return "Unknown stack error";
    }
}
