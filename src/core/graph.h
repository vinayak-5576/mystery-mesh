#ifndef MYSTERYMESH_GRAPH_H
#define MYSTERYMESH_GRAPH_H

#include <stdbool.h>

#define MM_GRAPH_MAX_VERTICES 96
#define MM_GRAPH_ID_MAX       32
#define MM_GRAPH_NAME_MAX     64
#define MM_GRAPH_LABEL_MAX    32

typedef enum GraphVertexType {
    GRAPH_VERTEX_INCIDENT = 0,
    GRAPH_VERTEX_SUSPECT = 1,
    GRAPH_VERTEX_EVIDENCE = 2
} GraphVertexType;

typedef enum GraphEdgeStatus {
    GRAPH_OK = 0,
    GRAPH_ERR_NULL = -1,
    GRAPH_ERR_INVALID_VERTEX = -2,
    GRAPH_ERR_SELF_LOOP = -3,
    GRAPH_ERR_DUPLICATE_EDGE = -4,
    GRAPH_ERR_ALLOC = -5
} GraphEdgeStatus;

typedef struct GraphAdjNode {
    int dest_vertex;
    char label[MM_GRAPH_LABEL_MAX];
    struct GraphAdjNode *next;
} GraphAdjNode;

typedef struct GraphVertex {
    int index;
    GraphVertexType type;
    char id[MM_GRAPH_ID_MAX];
    char name[MM_GRAPH_NAME_MAX];
    bool visible;
} GraphVertex;

typedef struct Graph {
    GraphVertex vertices[MM_GRAPH_MAX_VERTICES];
    GraphAdjNode *adj_lists[MM_GRAPH_MAX_VERTICES];
    int vertex_count;
    int edge_count;
} Graph;

bool graph_init(Graph *g, int vertex_count);
void graph_clear_edges(Graph *g);
void graph_free(Graph *g);

bool graph_set_vertex(Graph *g, int idx, GraphVertexType type,
                      const char *id, const char *name, bool visible);
void graph_set_vertex_visible(Graph *g, int idx, bool visible);
int graph_find_vertex(const Graph *g, const char *id);

bool graph_has_edge(const Graph *g, int u, int v);
const char *graph_get_edge_label(const Graph *g, int u, int v);
GraphEdgeStatus graph_add_edge(Graph *g, int u, int v, const char *label);
bool graph_remove_edge(Graph *g, int u, int v);

int graph_degree(const Graph *g, int u);
int graph_visible_vertex_count(const Graph *g);
const char *graph_vertex_type_name(GraphVertexType type);
const char *graph_edge_status_string(GraphEdgeStatus status);

#endif /* MYSTERYMESH_GRAPH_H */
