#include "queue.h"

#include <string.h>

bool queue_init(CircularQueue *q, int capacity) {
    int i;
    if (!q || capacity <= 0 || capacity > MM_QUEUE_MAX_CAPACITY) {
        return false;
    }
    q->front = 0;
    q->rear = capacity - 1;
    q->size = 0;
    q->capacity = capacity;
    for (i = 0; i < MM_QUEUE_MAX_CAPACITY; ++i) {
        q->items[i] = 0;
    }
    return true;
}

void queue_clear(CircularQueue *q) {
    if (!q || q->capacity <= 0) {
        return;
    }
    q->front = 0;
    q->rear = q->capacity - 1;
    q->size = 0;
}

bool queue_is_empty(const CircularQueue *q) {
    if (!q) {
        return true;
    }
    return q->size == 0;
}

bool queue_is_full(const CircularQueue *q) {
    if (!q || q->capacity <= 0) {
        return true;
    }
    return q->size >= q->capacity;
}

int queue_size(const CircularQueue *q) {
    if (!q) {
        return 0;
    }
    return q->size;
}

QueueStatus queue_enqueue(CircularQueue *q, int value) {
    if (!q || q->capacity <= 0 || q->capacity > MM_QUEUE_MAX_CAPACITY) {
        return QUEUE_ERR_INVALID;
    }
    if (queue_is_full(q)) {
        return QUEUE_ERR_OVERFLOW;
    }
    q->rear = (q->rear + 1) % q->capacity;
    q->items[q->rear] = value;
    q->size++;
    return QUEUE_OK;
}

QueueStatus queue_dequeue(CircularQueue *q, int *out_value) {
    if (!q || q->capacity <= 0 || q->capacity > MM_QUEUE_MAX_CAPACITY) {
        return QUEUE_ERR_INVALID;
    }
    if (queue_is_empty(q)) {
        return QUEUE_ERR_UNDERFLOW;
    }
    if (out_value) {
        *out_value = q->items[q->front];
    }
    q->front = (q->front + 1) % q->capacity;
    q->size--;
    return QUEUE_OK;
}

QueueStatus queue_peek(const CircularQueue *q, int *out_value) {
    if (!q || q->capacity <= 0 || q->capacity > MM_QUEUE_MAX_CAPACITY) {
        return QUEUE_ERR_INVALID;
    }
    if (queue_is_empty(q)) {
        return QUEUE_ERR_UNDERFLOW;
    }
    if (out_value) {
        *out_value = q->items[q->front];
    }
    return QUEUE_OK;
}

int queue_snapshot(const CircularQueue *q, int *out_items, int max_items) {
    int i;
    int limit;
    if (!q || !out_items || max_items <= 0 || q->capacity <= 0) {
        return 0;
    }
    limit = (q->size < max_items) ? q->size : max_items;
    for (i = 0; i < limit; ++i) {
        int idx = (q->front + i) % q->capacity;
        out_items[i] = q->items[idx];
    }
    return limit;
}

const char *queue_status_string(QueueStatus status) {
    switch (status) {
        case QUEUE_OK:            return "OK";
        case QUEUE_ERR_INVALID:   return "Invalid queue";
        case QUEUE_ERR_OVERFLOW:  return "Queue overflow";
        case QUEUE_ERR_UNDERFLOW: return "Queue underflow";
        default:                  return "Unknown queue error";
    }
}
