#ifndef MYSTERYMESH_DFS_H
#define MYSTERYMESH_DFS_H

#include "graph.h"

#include <stdbool.h>

#define MM_DFS_MAX_EVENTS 512

typedef enum DFSStatus {
    DFS_OK = 0,
    DFS_ERR_INVALID_VERTEX = -1,
    DFS_ERR_HIDDEN_VERTEX = -2
} DFSStatus;

typedef enum DFSEventType {
    DFS_EVENT_VISIT = 0,
    DFS_EVENT_SKIP_VISITED = 1,
    DFS_EVENT_BACKTRACK = 2
} DFSEventType;

typedef struct DFSEvent {
    DFSEventType type;
    int vertex;
    int parent_vertex;
    int depth;
    int component_id;
} DFSEvent;

typedef struct DFSTrace {
    DFSStatus status;
    int visit_order[MM_GRAPH_MAX_VERTICES];
    int visit_count;
    bool visited[MM_GRAPH_MAX_VERTICES];
    int max_depth;
    DFSEvent events[MM_DFS_MAX_EVENTS];
    int event_count;
} DFSTrace;

typedef struct DFSComponent {
    int component_id;
    int vertices[MM_GRAPH_MAX_VERTICES];
    int size;
    bool is_isolated;
} DFSComponent;

typedef struct DFSComponentsResult {
    int component_id_of[MM_GRAPH_MAX_VERTICES]; /* -1 if hidden */
    DFSComponent components[MM_GRAPH_MAX_VERTICES];
    int component_count;
    int isolated_count;
    DFSTrace trace;
} DFSComponentsResult;

DFSStatus dfs_traverse_from(const Graph *g, int start_vertex, DFSTrace *trace_out);
bool dfs_find_components(const Graph *g, DFSComponentsResult *out);
const char *dfs_event_type_name(DFSEventType type);

#endif /* MYSTERYMESH_DFS_H */
