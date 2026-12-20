#ifndef MYSTERYMESH_BFS_H
#define MYSTERYMESH_BFS_H

#include "graph.h"
#include "queue.h"

#include <stdbool.h>

#define MM_BFS_MAX_STEPS 256

typedef enum BFSStatus {
    BFS_PATH_FOUND = 0,
    BFS_NO_PATH = 1,
    BFS_ERR_INVALID_VERTEX = -1,
    BFS_ERR_HIDDEN_VERTEX = -2,
    BFS_ERR_QUEUE = -3
} BFSStatus;

typedef enum BFSEventType {
    BFS_EVENT_ENQUEUE = 0,
    BFS_EVENT_DEQUEUE = 1
} BFSEventType;

typedef struct BFSStep {
    BFSEventType type;
    int vertex;
    int parent_vertex; /* -1 if root or dequeue event */
    int queue_items[MM_GRAPH_MAX_VERTICES];
    int queue_slots[MM_GRAPH_MAX_VERTICES]; /* -1 when slot empty in circular buffer */
    int queue_size;
    int queue_front;
    int queue_rear;
    bool visited_snapshot[MM_GRAPH_MAX_VERTICES];
    int parent_snapshot[MM_GRAPH_MAX_VERTICES];
} BFSStep;

typedef struct BFSResult {
    BFSStatus status;
    int source;
    int destination;
    bool found;
    int queue_capacity;

    int path_vertices[MM_GRAPH_MAX_VERTICES];
    char path_edge_labels[MM_GRAPH_MAX_VERTICES][MM_GRAPH_LABEL_MAX];
    int path_length; /* Number of vertices in path */
    int edge_count;  /* path_length - 1 when found */

    int visit_order[MM_GRAPH_MAX_VERTICES];
    int visit_count;

    int parent[MM_GRAPH_MAX_VERTICES];
    bool visited[MM_GRAPH_MAX_VERTICES];

    BFSStep steps[MM_BFS_MAX_STEPS];
    int step_count;
} BFSResult;

BFSStatus bfs_shortest_path(const Graph *g, int source, int destination, BFSResult *out);
const char *bfs_status_string(BFSStatus status);

#endif /* MYSTERYMESH_BFS_H */
