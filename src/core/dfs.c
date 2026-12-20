#include "dfs.h"

#include <string.h>

static void record_dfs_event(DFSTrace *trace, DFSEventType type, int vertex,
                             int parent, int depth, int component_id) {
    DFSEvent *ev;
    if (!trace || trace->event_count >= MM_DFS_MAX_EVENTS) {
        return;
    }
    ev = &trace->events[trace->event_count];
    ev->type = type;
    ev->vertex = vertex;
    ev->parent_vertex = parent;
    ev->depth = depth;
    ev->component_id = component_id;
    trace->event_count++;
}

static void dfs_visit_rec(const Graph *g, int u, int parent, int depth,
                          int component_id, DFSTrace *trace,
                          DFSComponent *comp_out,
                          int component_id_of[MM_GRAPH_MAX_VERTICES]) {
    const GraphAdjNode *adj;

    trace->visited[u] = true;
    if (trace->visit_count < MM_GRAPH_MAX_VERTICES) {
        trace->visit_order[trace->visit_count++] = u;
    }
    if (depth > trace->max_depth) {
        trace->max_depth = depth;
    }
    if (component_id_of) {
        component_id_of[u] = component_id;
    }
    if (comp_out && comp_out->size < MM_GRAPH_MAX_VERTICES) {
        comp_out->vertices[comp_out->size++] = u;
    }

    record_dfs_event(trace, DFS_EVENT_VISIT, u, parent, depth, component_id);

    adj = g->adj_lists[u];
    while (adj != NULL) {
        int v = adj->dest_vertex;
        if (v >= 0 && v < g->vertex_count && g->vertices[v].visible) {
            if (!trace->visited[v]) {
                dfs_visit_rec(g, v, u, depth + 1, component_id,
                              trace, comp_out, component_id_of);
            } else if (v != parent) {
                /* Cycle-safe: already visited non-parent neighbour skipped. */
                record_dfs_event(trace, DFS_EVENT_SKIP_VISITED, v, u, depth + 1, component_id);
            }
        }
        adj = adj->next;
    }

    record_dfs_event(trace, DFS_EVENT_BACKTRACK, u, parent, depth, component_id);
}

DFSStatus dfs_traverse_from(const Graph *g, int start_vertex, DFSTrace *trace_out) {
    if (!trace_out) {
        return DFS_ERR_INVALID_VERTEX;
    }
    memset(trace_out, 0, sizeof(*trace_out));

    if (!g || start_vertex < 0 || start_vertex >= g->vertex_count) {
        trace_out->status = DFS_ERR_INVALID_VERTEX;
        return trace_out->status;
    }
    if (!g->vertices[start_vertex].visible) {
        trace_out->status = DFS_ERR_HIDDEN_VERTEX;
        return trace_out->status;
    }

    dfs_visit_rec(g, start_vertex, -1, 0, 0, trace_out, NULL, NULL);
    trace_out->status = DFS_OK;
    return DFS_OK;
}

bool dfs_find_components(const Graph *g, DFSComponentsResult *out) {
    int i;
    if (!g || !out) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    for (i = 0; i < MM_GRAPH_MAX_VERTICES; ++i) {
        out->component_id_of[i] = -1;
    }

    for (i = 0; i < g->vertex_count; ++i) {
        if (g->vertices[i].visible && !out->trace.visited[i]) {
            int cid = out->component_count;
            DFSComponent *comp = &out->components[cid];
            comp->component_id = cid;
            comp->size = 0;
            dfs_visit_rec(g, i, -1, 0, cid, &out->trace, comp, out->component_id_of);
            comp->is_isolated = (comp->size == 1);
            if (comp->is_isolated) {
                out->isolated_count++;
            }
            out->component_count++;
        }
    }

    out->trace.status = DFS_OK;
    return true;
}

const char *dfs_event_type_name(DFSEventType type) {
    switch (type) {
        case DFS_EVENT_VISIT:        return "VISIT";
        case DFS_EVENT_SKIP_VISITED: return "SKIP_CYCLE";
        case DFS_EVENT_BACKTRACK:    return "BACKTRACK";
        default:                     return "UNKNOWN";
    }
}
