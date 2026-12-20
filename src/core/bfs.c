#include "bfs.h"

#include <stdio.h>
#include <string.h>

static void record_bfs_step(BFSResult *out, BFSEventType type, int vertex,
                            int parent_vertex, const CircularQueue *q,
                            const bool visited[MM_GRAPH_MAX_VERTICES],
                            const int parents[MM_GRAPH_MAX_VERTICES]) {
    BFSStep *step;
    int i;
    if (!out || out->step_count >= MM_BFS_MAX_STEPS) {
        return;
    }
    step = &out->steps[out->step_count];
    step->type = type;
    step->vertex = vertex;
    step->parent_vertex = parent_vertex;
    step->queue_size = queue_snapshot(q, step->queue_items, MM_GRAPH_MAX_VERTICES);
    step->queue_front = q->front;
    step->queue_rear = q->rear;
    for (i = 0; i < MM_GRAPH_MAX_VERTICES; ++i) {
        step->queue_slots[i] = -1;
        step->visited_snapshot[i] = visited[i];
        step->parent_snapshot[i] = parents[i];
    }
    if (q && q->capacity > 0 && q->size > 0) {
        for (i = 0; i < q->size; ++i) {
            int slot_idx = (q->front + i) % q->capacity;
            if (slot_idx >= 0 && slot_idx < MM_GRAPH_MAX_VERTICES) {
                step->queue_slots[slot_idx] = q->items[slot_idx];
            }
        }
    }
    out->step_count++;
}

BFSStatus bfs_shortest_path(const Graph *g, int source, int destination, BFSResult *out) {
    CircularQueue q;
    int i;

    if (!out) {
        return BFS_ERR_INVALID_VERTEX;
    }
    memset(out, 0, sizeof(*out));
    out->source = source;
    out->destination = destination;
    for (i = 0; i < MM_GRAPH_MAX_VERTICES; ++i) {
        out->parent[i] = -1;
        out->visited[i] = false;
    }

    if (!g || source < 0 || source >= g->vertex_count ||
        destination < 0 || destination >= g->vertex_count) {
        out->status = BFS_ERR_INVALID_VERTEX;
        return out->status;
    }

    if (!g->vertices[source].visible || !g->vertices[destination].visible) {
        out->status = BFS_ERR_HIDDEN_VERTEX;
        return out->status;
    }

    if (!queue_init(&q, g->vertex_count)) {
        out->status = BFS_ERR_QUEUE;
        return out->status;
    }
    out->queue_capacity = q.capacity;

    /* Mark visited ON ENQUEUE so cyclic graphs never enqueue a vertex twice. */
    out->visited[source] = true;
    out->parent[source] = -1;
    if (queue_enqueue(&q, source) != QUEUE_OK) {
        out->status = BFS_ERR_QUEUE;
        return out->status;
    }
    record_bfs_step(out, BFS_EVENT_ENQUEUE, source, -1, &q, out->visited, out->parent);

    while (!queue_is_empty(&q)) {
        int current = -1;
        const GraphAdjNode *adj;

        if (queue_dequeue(&q, &current) != QUEUE_OK) {
            out->status = BFS_ERR_QUEUE;
            return out->status;
        }
        if (out->visit_count < MM_GRAPH_MAX_VERTICES) {
            out->visit_order[out->visit_count++] = current;
        }
        record_bfs_step(out, BFS_EVENT_DEQUEUE, current, -1, &q, out->visited, out->parent);

        if (current == destination) {
            out->found = true;
            break;
        }

        adj = g->adj_lists[current];
        while (adj != NULL) {
            int next_v = adj->dest_vertex;
            if (next_v >= 0 && next_v < g->vertex_count &&
                g->vertices[next_v].visible && !out->visited[next_v]) {
                out->visited[next_v] = true;
                out->parent[next_v] = current;
                if (queue_enqueue(&q, next_v) != QUEUE_OK) {
                    out->status = BFS_ERR_QUEUE;
                    return out->status;
                }
                record_bfs_step(out, BFS_EVENT_ENQUEUE, next_v, current, &q, out->visited, out->parent);
            }
            adj = adj->next;
        }
    }

    if (!out->found) {
        out->status = BFS_NO_PATH;
        return out->status;
    }

    /* Reconstruct shortest path backwards from destination via parent[]. */
    {
        int rev[MM_GRAPH_MAX_VERTICES];
        int rev_len = 0;
        int cur = destination;

        while (cur != -1 && rev_len < MM_GRAPH_MAX_VERTICES) {
            rev[rev_len++] = cur;
            cur = out->parent[cur];
        }

        out->path_length = rev_len;
        out->edge_count = (rev_len > 0) ? (rev_len - 1) : 0;
        for (i = 0; i < rev_len; ++i) {
            out->path_vertices[i] = rev[rev_len - 1 - i];
        }
        for (i = 0; i < out->edge_count; ++i) {
            const char *lbl = graph_get_edge_label(g, out->path_vertices[i],
                                                   out->path_vertices[i + 1]);
            snprintf(out->path_edge_labels[i], MM_GRAPH_LABEL_MAX, "%s", lbl ? lbl : "");
        }
    }

    out->status = BFS_PATH_FOUND;
    return out->status;
}

const char *bfs_status_string(BFSStatus status) {
    switch (status) {
        case BFS_PATH_FOUND:         return "PATH_FOUND";
        case BFS_NO_PATH:            return "NO_PATH";
        case BFS_ERR_INVALID_VERTEX: return "INVALID_VERTEX";
        case BFS_ERR_HIDDEN_VERTEX:  return "HIDDEN_VERTEX";
        case BFS_ERR_QUEUE:          return "QUEUE_ERROR";
        default:                     return "UNKNOWN";
    }
}
