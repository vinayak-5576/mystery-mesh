#ifndef MYSTERYMESH_QUEUE_H
#define MYSTERYMESH_QUEUE_H

#include <stdbool.h>

#define MM_QUEUE_MAX_CAPACITY 96

typedef enum QueueStatus {
    QUEUE_OK = 0,
    QUEUE_ERR_INVALID = -1,
    QUEUE_ERR_OVERFLOW = -2,
    QUEUE_ERR_UNDERFLOW = -3
} QueueStatus;

typedef struct CircularQueue {
    int items[MM_QUEUE_MAX_CAPACITY];
    int front;
    int rear;
    int size;
    int capacity;
} CircularQueue;

bool queue_init(CircularQueue *q, int capacity);
void queue_clear(CircularQueue *q);
bool queue_is_empty(const CircularQueue *q);
bool queue_is_full(const CircularQueue *q);
int queue_size(const CircularQueue *q);

QueueStatus queue_enqueue(CircularQueue *q, int value);
QueueStatus queue_dequeue(CircularQueue *q, int *out_value);
QueueStatus queue_peek(const CircularQueue *q, int *out_value);

/* Copy current queue items in FIFO order into out_items. Returns items copied. */
int queue_snapshot(const CircularQueue *q, int *out_items, int max_items);
const char *queue_status_string(QueueStatus status);

#endif /* MYSTERYMESH_QUEUE_H */
