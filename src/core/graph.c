#include "graph.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool is_valid_vertex(const Graph *g, int u) {
    return g != NULL && u >= 0 && u < g->vertex_count;
}

static void free_adj_list(GraphAdjNode *head) {
    while (head != NULL) {
        GraphAdjNode *next = head->next;
        free(head);
        head = next;
    }
}

static GraphAdjNode *create_adj_node(int dest, const char *label) {
    GraphAdjNode *node = (GraphAdjNode *)malloc(sizeof(GraphAdjNode));
    if (!node) {
        return NULL;
    }
    node->dest_vertex = dest;
    snprintf(node->label, MM_GRAPH_LABEL_MAX, "%s", label ? label : "");
    node->next = NULL;
    return node;
}

static void append_adj_node(GraphAdjNode **head, GraphAdjNode *node) {
    if (*head == NULL) {
        *head = node;
        return;
    }
    {
        GraphAdjNode *cur = *head;
        while (cur->next != NULL) {
            cur = cur->next;
        }
        cur->next = node;
    }
}

static bool remove_directed_node(GraphAdjNode **head, int dest) {
    GraphAdjNode *cur = *head;
    GraphAdjNode *prev = NULL;

    while (cur != NULL) {
        if (cur->dest_vertex == dest) {
            if (prev == NULL) {
                *head = cur->next;
            } else {
                prev->next = cur->next;
            }
            free(cur);
            return true;
        }
        prev = cur;
        cur = cur->next;
    }
    return false;
}

bool graph_init(Graph *g, int vertex_count) {
    int i;
    if (!g || vertex_count <= 0 || vertex_count > MM_GRAPH_MAX_VERTICES) {
        return false;
    }
    memset(g, 0, sizeof(*g));
    g->vertex_count = vertex_count;
    g->edge_count = 0;
    for (i = 0; i < MM_GRAPH_MAX_VERTICES; ++i) {
        g->adj_lists[i] = NULL;
        g->vertices[i].index = i;
        g->vertices[i].visible = false;
    }
    return true;
}

void graph_clear_edges(Graph *g) {
    int i;
    if (!g) {
        return;
    }
    for (i = 0; i < g->vertex_count; ++i) {
        free_adj_list(g->adj_lists[i]);
        g->adj_lists[i] = NULL;
    }
    g->edge_count = 0;
}

void graph_free(Graph *g) {
    int i;
    if (!g) {
        return;
    }
    for (i = 0; i < MM_GRAPH_MAX_VERTICES; ++i) {
        free_adj_list(g->adj_lists[i]);
        g->adj_lists[i] = NULL;
    }
    g->vertex_count = 0;
    g->edge_count = 0;
}

bool graph_set_vertex(Graph *g, int idx, GraphVertexType type,
                      const char *id, const char *name, bool visible) {
    if (!is_valid_vertex(g, idx) || !id) {
        return false;
    }
    g->vertices[idx].index = idx;
    g->vertices[idx].type = type;
    snprintf(g->vertices[idx].id, MM_GRAPH_ID_MAX, "%s", id);
    snprintf(g->vertices[idx].name, MM_GRAPH_NAME_MAX, "%s", name ? name : id);
    g->vertices[idx].visible = visible;
    return true;
}

void graph_set_vertex_visible(Graph *g, int idx, bool visible) {
    if (!is_valid_vertex(g, idx)) {
        return;
    }
    g->vertices[idx].visible = visible;
}

int graph_find_vertex(const Graph *g, const char *id) {
    int i;
    if (!g || !id) {
        return -1;
    }
    for (i = 0; i < g->vertex_count; ++i) {
        if (strcmp(g->vertices[i].id, id) == 0) {
            return i;
        }
    }
    return -1;
}

bool graph_has_edge(const Graph *g, int u, int v) {
    const GraphAdjNode *cur;
    if (!is_valid_vertex(g, u) || !is_valid_vertex(g, v)) {
        return false;
    }
    cur = g->adj_lists[u];
    while (cur != NULL) {
        if (cur->dest_vertex == v) {
            return true;
        }
        cur = cur->next;
    }
    return false;
}

const char *graph_get_edge_label(const Graph *g, int u, int v) {
    const GraphAdjNode *cur;
    if (!is_valid_vertex(g, u) || !is_valid_vertex(g, v)) {
        return NULL;
    }
    cur = g->adj_lists[u];
    while (cur != NULL) {
        if (cur->dest_vertex == v) {
            return cur->label;
        }
        cur = cur->next;
    }
    return NULL;
}

GraphEdgeStatus graph_add_edge(Graph *g, int u, int v, const char *label) {
    GraphAdjNode *node_uv;
    GraphAdjNode *node_vu;

    if (!g) {
        return GRAPH_ERR_NULL;
    }
    if (!is_valid_vertex(g, u) || !is_valid_vertex(g, v)) {
        return GRAPH_ERR_INVALID_VERTEX;
    }
    if (u == v) {
        return GRAPH_ERR_SELF_LOOP;
    }
    if (graph_has_edge(g, u, v)) {
        return GRAPH_ERR_DUPLICATE_EDGE;
    }

    node_uv = create_adj_node(v, label);
    node_vu = create_adj_node(u, label);
    if (!node_uv || !node_vu) {
        free(node_uv);
        free(node_vu);
        return GRAPH_ERR_ALLOC;
    }

    /* Undirected edge: insert into both u's and v's singly linked neighbour lists. */
    append_adj_node(&g->adj_lists[u], node_uv);
    append_adj_node(&g->adj_lists[v], node_vu);
    g->edge_count++;
    return GRAPH_OK;
}

bool graph_remove_edge(Graph *g, int u, int v) {
    bool removed_uv;
    bool removed_vu;
    if (!is_valid_vertex(g, u) || !is_valid_vertex(g, v)) {
        return false;
    }
    removed_uv = remove_directed_node(&g->adj_lists[u], v);
    removed_vu = remove_directed_node(&g->adj_lists[v], u);
    if (removed_uv && removed_vu) {
        if (g->edge_count > 0) {
            g->edge_count--;
        }
        return true;
    }
    return false;
}

int graph_degree(const Graph *g, int u) {
    const GraphAdjNode *cur;
    int deg = 0;
    if (!is_valid_vertex(g, u)) {
        return 0;
    }
    cur = g->adj_lists[u];
    while (cur != NULL) {
        deg++;
        cur = cur->next;
    }
    return deg;
}

int graph_visible_vertex_count(const Graph *g) {
    int i;
    int count = 0;
    if (!g) {
        return 0;
    }
    for (i = 0; i < g->vertex_count; ++i) {
        if (g->vertices[i].visible) {
            count++;
        }
    }
    return count;
}

const char *graph_vertex_type_name(GraphVertexType type) {
    switch (type) {
        case GRAPH_VERTEX_INCIDENT: return "INCIDENT";
        case GRAPH_VERTEX_SUSPECT:  return "SUSPECT";
        case GRAPH_VERTEX_EVIDENCE: return "EVIDENCE";
        default:                    return "UNKNOWN";
    }
}

const char *graph_edge_status_string(GraphEdgeStatus status) {
    switch (status) {
        case GRAPH_OK:                 return "OK";
        case GRAPH_ERR_NULL:           return "Null graph";
        case GRAPH_ERR_INVALID_VERTEX: return "Invalid vertex index";
        case GRAPH_ERR_SELF_LOOP:      return "Self-loop rejected";
        case GRAPH_ERR_DUPLICATE_EDGE: return "Duplicate edge rejected";
        case GRAPH_ERR_ALLOC:          return "Memory allocation failed";
        default:                       return "Unknown graph error";
    }
}
