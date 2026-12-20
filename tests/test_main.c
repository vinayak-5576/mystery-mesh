#include "../src/core/bfs.h"
#include "../src/core/case_chime.h"
#include "../src/core/case_loader.h"
#include "../src/core/case_model.h"
#include "../src/core/deduction.h"
#include "../src/core/dfs.h"
#include "../src/core/dialogue.h"
#include "../src/core/expression.h"
#include "../src/core/game.h"
#include "../src/core/graph.h"
#include "../src/core/hash.h"
#include "../src/core/hypothesis.h"
#include "../src/core/queue.h"
#include "../src/core/stack.h"
#include "../src/core/stats.h"

#include <stdio.h>
#include <string.h>

static int g_tests_run = 0;
static int g_tests_failed = 0;

#define ASSERT_TRUE(cond, msg) do { \
    g_tests_run++; \
    if (!(cond)) { \
        g_tests_failed++; \
        fprintf(stderr, "FAIL [%s:%d]: %s (%s)\n", __FILE__, __LINE__, #cond, (msg)); \
    } \
} while (0)

#define ASSERT_EQ_INT(actual, expected, msg) do { \
    int _a = (actual); \
    int _e = (expected); \
    g_tests_run++; \
    if (_a != _e) { \
        g_tests_failed++; \
        fprintf(stderr, "FAIL [%s:%d]: expected %d, got %d (%s)\n", \
                __FILE__, __LINE__, _e, _a, (msg)); \
    } \
} while (0)

#define ASSERT_STR_EQ(a, b, msg) do { \
    const char *_sa = (a); \
    const char *_sb = (b); \
    g_tests_run++; \
    if ((_sa == NULL && _sb != NULL) || (_sa != NULL && _sb == NULL) || \
        (_sa != NULL && _sb != NULL && strcmp(_sa, _sb) != 0)) { \
        g_tests_failed++; \
        fprintf(stderr, "FAIL [%s:%d]: strings differ (%s)\n", __FILE__, __LINE__, (msg)); \
    } \
} while (0)

static void inspect_all_playable_evidence(GameState *gs) {
    const char *ids[9] = {"C01", "C02", "C03", "C04", "C05", "C06", "C07", "C08", "C09"};
    LocationActionResult ar;
    int i;

    ASSERT_TRUE(game_perform_location_action(gs, "ACT_ARCHIVE_DRAWER", &ar),
                "Archive drawer action unlocks C07");
    for (i = 0; i < 9; ++i) {
        InspectResult res;
        bool ok = game_inspect_evidence(gs, ids[i], &res);
        ASSERT_TRUE(ok, "Inspect playable card should succeed after drawer unlock");
    }
}

/* ---------------- Milestone 2 & 3 Restored Tests ---------------- */

static void test_all_32_evidence_combinations_for_case(const Case *c) {
    ExprNode *tree = NULL;
    char err[128];
    int mask;
    int satisfied_without_e = 0;
    int satisfied_with_e = 0;

    ASSERT_EQ_INT(expr_build_from_postfix(c->postfix_proof_expr, &tree, err, sizeof(err)),
                  EXPR_OK, "Build chime proof expression tree");

    for (mask = 0; mask < 32; ++mask) {
        bool a = (mask & 1) != 0;
        bool b = (mask & 2) != 0;
        bool c_link = (mask & 4) != 0;
        bool d = (mask & 8) != 0;
        bool e = (mask & 16) != 0;

        bool accepted[MM_MAX_LINKS];
        int cited[5];
        int cited_count = 0;
        VerdictResult vr;

        memset(accepted, 0, sizeof(accepted));
        if (a) { accepted[0] = true; cited[cited_count++] = 0; }
        if (b) { accepted[1] = true; cited[cited_count++] = 1; }
        if (c_link) { accepted[2] = true; cited[cited_count++] = 2; }
        if (d) { accepted[3] = true; cited[cited_count++] = 3; }
        if (e) { accepted[4] = true; cited[cited_count++] = 4; }

        deduction_evaluate_verdict(c, tree, accepted, 2, 0, cited, cited_count, &vr);

        if (a && b && (c_link || d)) {
            ASSERT_TRUE(vr.proof_satisfied, "Valid combo must satisfy proof tree");
            ASSERT_EQ_INT(vr.remaining_candidates.count, 1, "Valid combo leaves 1 suspect");
            ASSERT_EQ_INT(suspect_set_first_index(&vr.remaining_candidates), 2,
                          "Sole remaining candidate is Isha (index 2)");
            ASSERT_EQ_INT(vr.status, VERDICT_SOLVED, "Valid combo solves case");
            if (e) {
                satisfied_with_e++;
            } else {
                satisfied_without_e++;
            }
        } else {
            ASSERT_TRUE(!vr.proof_satisfied, "Incomplete combo fails proof tree");
            ASSERT_TRUE(vr.remaining_candidates.count >= 2,
                        "Incomplete combo retains >= 2 candidates");
            ASSERT_EQ_INT(vr.status, VERDICT_INCOMPLETE_PROOF, "VERDICT_INCOMPLETE_PROOF");
        }
    }

    ASSERT_EQ_INT(satisfied_without_e, 3, "Exactly 3 combos satisfy proof when E=0");
    ASSERT_EQ_INT(satisfied_with_e, 3, "Exactly 3 combos satisfy proof when E=1");

    expr_free(tree);
}

static void test_hash_table_and_dynamic_prime(void) {
    HashTable ht;
    HashProbeTrace tr;
    int kind = 0, idx = -1;
    const char *keys[7] = {"A", "H", "O", "V", "C01", "C08", "S03"};
    size_t i;
    bool saw_collision = false;

    ASSERT_TRUE(hash_is_prime(59), "59 is prime");
    ASSERT_EQ_INT((int)hash_next_prime(54), 59, "Next prime >= 54 is 59");
    ASSERT_EQ_INT((int)hash_next_prime(31), 31, "Next prime >= 31 is 31");

    ASSERT_TRUE(!hash_table_init(&ht, 10), "Non-prime capacity 10 rejected");
    ASSERT_TRUE(!hash_table_init(&ht, 2), "Capacity < 3 rejected");
    ASSERT_TRUE(hash_table_init(&ht, 7), "Prime capacity 7 initialized");

    ASSERT_EQ_INT((int)hash_primary("A", 7), (int)hash_primary("H", 7),
                  "A and H collide at h1 under capacity 7");

    for (i = 0; i < 7; ++i) {
        ASSERT_TRUE(hash_table_insert(&ht, keys[i], HASH_KIND_EVIDENCE, (int)i, &tr),
                    "Insert into capacity 7 succeeds");
        if (tr.collisions > 0) {
            saw_collision = true;
        }
    }
    ASSERT_TRUE(saw_collision, "Colliding keys trigger double-hashing probes");
    ASSERT_TRUE(!hash_table_insert(&ht, "NEWKEY", HASH_KIND_EVIDENCE, 99, &tr),
                "Full hash table rejects new insert");

    for (i = 0; i < 7; ++i) {
        ASSERT_TRUE(hash_table_lookup(&ht, keys[i], &kind, &idx, &tr), "Inserted key found");
        ASSERT_EQ_INT(idx, (int)i, "Lookup index matches inserted index");
    }

    ASSERT_TRUE(!hash_table_lookup(&ht, "MISSING", &kind, &idx, &tr), "Missing key returns false");
    ASSERT_TRUE(!tr.hit && tr.total_probes > 0, "Miss trace records probes");

    ASSERT_TRUE(hash_table_remove(&ht, "A", &tr), "Remove existing key A");
    ASSERT_TRUE(!hash_table_lookup(&ht, "A", &kind, &idx, &tr), "Removed key A not found");
    ASSERT_TRUE(hash_table_lookup(&ht, "H", &kind, &idx, &tr),
                "Colliding key H still found after A removed");

    hash_table_free(&ht);

    {
        GameState gs;
        char err[128];
        ASSERT_TRUE(game_init(&gs, case_get_thirteenth_chime(), err, sizeof(err)), "Init succeeds");
        ASSERT_TRUE(hash_is_prime(gs.id_table.capacity), "Dynamic hash capacity is prime");
        ASSERT_TRUE(gs.id_table.capacity > gs.id_table.count, "Load factor < 1.0");
        ASSERT_TRUE(gs.id_table.capacity >= 53, "Dynamic capacity scaled for Case 01 items");
        game_free(&gs);
    }
}

static void test_stack_overflow_and_underflow(void) {
    HistoryStack s;
    HistoryEntry e1 = {0, "A", "C01", "C02", "places inside"};
    HistoryEntry e2 = {1, "B", "C03", "C04", "matches metal"};
    HistoryEntry e3 = {2, "C", "C05", "C06", "matches pitch"};
    HistoryEntry out;

    ASSERT_TRUE(!stack_init(&s, 0), "Capacity 0 invalid");
    ASSERT_TRUE(!stack_init(&s, MM_STACK_MAX_CAPACITY + 1), "Capacity above max invalid");
    ASSERT_TRUE(stack_init(&s, 2), "Capacity 2 valid");

    ASSERT_EQ_INT(stack_pop(&s, &out), STACK_ERR_UNDERFLOW, "Pop empty underflows");
    ASSERT_EQ_INT(stack_peek(&s, &out), STACK_ERR_UNDERFLOW, "Peek empty underflows");

    ASSERT_EQ_INT(stack_push(&s, e1), STACK_OK, "Push 1");
    ASSERT_EQ_INT(stack_push(&s, e2), STACK_OK, "Push 2");
    ASSERT_TRUE(stack_is_full(&s), "Stack full");
    ASSERT_EQ_INT(stack_push(&s, e3), STACK_ERR_OVERFLOW, "Push 3 overflows");

    ASSERT_EQ_INT(stack_pop(&s, &out), STACK_OK, "Pop 2");
    ASSERT_TRUE(strcmp(out.link_id, "B") == 0, "LIFO returns B");
    ASSERT_EQ_INT(stack_pop(&s, &out), STACK_OK, "Pop 1");
    ASSERT_TRUE(strcmp(out.link_id, "A") == 0, "LIFO returns A");
    ASSERT_TRUE(stack_is_empty(&s), "Empty");
    ASSERT_EQ_INT(stack_pop(&s, &out), STACK_ERR_UNDERFLOW, "Extra pop underflows");
}

static void test_graph_primitives_and_circular_queue(void) {
    Graph g;
    CircularQueue q;
    int val = 0;
    int snap[4];

    ASSERT_TRUE(!graph_init(&g, 0), "0 vertices invalid");
    ASSERT_TRUE(!graph_init(&g, MM_GRAPH_MAX_VERTICES + 1), "Too many vertices invalid");
    ASSERT_TRUE(graph_init(&g, 4), "4-vertex graph initialized");

    graph_set_vertex(&g, 0, GRAPH_VERTEX_INCIDENT, "V0", "Node 0", true);
    graph_set_vertex(&g, 1, GRAPH_VERTEX_EVIDENCE, "V1", "Node 1", true);
    graph_set_vertex(&g, 2, GRAPH_VERTEX_EVIDENCE, "V2", "Node 2", true);
    graph_set_vertex(&g, 3, GRAPH_VERTEX_SUSPECT,  "V3", "Node 3", false);

    ASSERT_EQ_INT(graph_add_edge(&g, 0, 0, "self"), GRAPH_ERR_SELF_LOOP, "Self-loop rejected");
    ASSERT_EQ_INT(graph_add_edge(&g, -1, 1, "bad"), GRAPH_ERR_INVALID_VERTEX, "Negative vertex rejected");
    ASSERT_EQ_INT(graph_add_edge(&g, 0, 5, "bad"), GRAPH_ERR_INVALID_VERTEX, "Out-of-range vertex rejected");

    ASSERT_EQ_INT(graph_add_edge(&g, 0, 1, "relA"), GRAPH_OK, "Edge 0-1 added");
    ASSERT_TRUE(graph_has_edge(&g, 0, 1) && graph_has_edge(&g, 1, 0), "Undirected edge in both lists");
    ASSERT_EQ_INT(g.edge_count, 1, "Edge count is 1");
    ASSERT_EQ_INT(graph_degree(&g, 0), 1, "Degree of 0 is 1");

    ASSERT_EQ_INT(graph_add_edge(&g, 0, 1, "dup"), GRAPH_ERR_DUPLICATE_EDGE, "Duplicate edge rejected");
    ASSERT_EQ_INT(graph_add_edge(&g, 1, 0, "dup"), GRAPH_ERR_DUPLICATE_EDGE, "Reversed duplicate rejected");

    ASSERT_TRUE(graph_remove_edge(&g, 0, 1), "Edge 0-1 removed");
    ASSERT_TRUE(!graph_has_edge(&g, 0, 1) && !graph_has_edge(&g, 1, 0), "Removed from both lists");
    ASSERT_EQ_INT(g.edge_count, 0, "Edge count back to 0");
    ASSERT_TRUE(!graph_remove_edge(&g, 0, 1), "Removing nonexistent edge returns false");
    graph_free(&g);

    ASSERT_TRUE(!queue_init(&q, 0), "Capacity 0 rejected");
    ASSERT_TRUE(queue_init(&q, 4), "Capacity 4 initialized");
    ASSERT_TRUE(queue_is_empty(&q), "Initially empty");
    ASSERT_EQ_INT(queue_dequeue(&q, &val), QUEUE_ERR_UNDERFLOW, "Dequeue empty underflows");
    ASSERT_EQ_INT(queue_peek(&q, &val), QUEUE_ERR_UNDERFLOW, "Peek empty underflows");

    ASSERT_EQ_INT(queue_enqueue(&q, 10), QUEUE_OK, "Enqueue 10");
    ASSERT_EQ_INT(queue_enqueue(&q, 20), QUEUE_OK, "Enqueue 20");
    ASSERT_EQ_INT(queue_enqueue(&q, 30), QUEUE_OK, "Enqueue 30");
    ASSERT_EQ_INT(queue_enqueue(&q, 40), QUEUE_OK, "Enqueue 40");
    ASSERT_TRUE(queue_is_full(&q), "Queue full");
    ASSERT_EQ_INT(queue_enqueue(&q, 50), QUEUE_ERR_OVERFLOW, "Enqueue 50 overflows");

    ASSERT_EQ_INT(queue_dequeue(&q, &val), QUEUE_OK, "Dequeue 10");
    ASSERT_EQ_INT(val, 10, "First out is 10");
    ASSERT_EQ_INT(queue_dequeue(&q, &val), QUEUE_OK, "Dequeue 20");
    ASSERT_EQ_INT(val, 20, "Second out is 20");

    ASSERT_EQ_INT(queue_enqueue(&q, 50), QUEUE_OK, "Enqueue 50 wraps rear to 0");
    ASSERT_EQ_INT(queue_enqueue(&q, 60), QUEUE_OK, "Enqueue 60 wraps rear to 1");
    ASSERT_EQ_INT(q.front, 2, "Front index is 2");
    ASSERT_EQ_INT(q.rear, 1, "Rear index wrapped to 1");
    ASSERT_EQ_INT(queue_snapshot(&q, snap, 4), 4, "Snapshot returns 4 items");
    ASSERT_EQ_INT(snap[0], 30, "FIFO[0]==30");
    ASSERT_EQ_INT(snap[1], 40, "FIFO[1]==40");
    ASSERT_EQ_INT(snap[2], 50, "FIFO[2]==50");
    ASSERT_EQ_INT(snap[3], 60, "FIFO[3]==60");

    ASSERT_EQ_INT(queue_dequeue(&q, &val), QUEUE_OK, "Dequeue 30");
    ASSERT_EQ_INT(queue_dequeue(&q, &val), QUEUE_OK, "Dequeue 40");
    ASSERT_EQ_INT(queue_dequeue(&q, &val), QUEUE_OK, "Dequeue 50");
    ASSERT_EQ_INT(queue_dequeue(&q, &val), QUEUE_OK, "Dequeue 60");
    ASSERT_TRUE(queue_is_empty(&q), "Empty after draining");
    ASSERT_EQ_INT(queue_dequeue(&q, &val), QUEUE_ERR_UNDERFLOW, "Post-drain underflow");
}

static void test_bfs_and_dfs_edge_cases(void) {
    Graph g;
    BFSResult bfs;
    DFSTrace dfs_tr;
    DFSComponentsResult comps;
    int i;
    bool saw_cycle_skip = false;
    bool saw_backtrack = false;

    ASSERT_TRUE(graph_init(&g, 6), "Init 6-vertex test graph");
    graph_set_vertex(&g, 0, GRAPH_VERTEX_INCIDENT, "V0", "V0", true);
    graph_set_vertex(&g, 1, GRAPH_VERTEX_EVIDENCE, "V1", "V1", true);
    graph_set_vertex(&g, 2, GRAPH_VERTEX_EVIDENCE, "V2", "V2", true);
    graph_set_vertex(&g, 3, GRAPH_VERTEX_SUSPECT,  "V3", "V3", true);
    graph_set_vertex(&g, 4, GRAPH_VERTEX_EVIDENCE, "V4", "V4", true);
    graph_set_vertex(&g, 5, GRAPH_VERTEX_EVIDENCE, "V5", "V5", false);

    /* Cyclic diamond (multiple valid shortest paths 0->3), isolated 4, hidden 5 */
    graph_add_edge(&g, 0, 1, "e01");
    graph_add_edge(&g, 0, 2, "e02");
    graph_add_edge(&g, 1, 3, "e13");
    graph_add_edge(&g, 2, 3, "e23");

    ASSERT_EQ_INT(bfs_shortest_path(&g, 0, 3, &bfs), BFS_PATH_FOUND, "BFS finds path in diamond");
    ASSERT_EQ_INT(bfs.edge_count, 2, "Shortest path has 2 edges");
    ASSERT_EQ_INT(bfs.path_length, 3, "Shortest path has 3 vertices");
    ASSERT_EQ_INT(bfs.path_vertices[0], 0, "Starts at 0");
    ASSERT_EQ_INT(bfs.path_vertices[2], 3, "Ends at 3");

    ASSERT_EQ_INT(bfs_shortest_path(&g, 1, 1, &bfs), BFS_PATH_FOUND, "Source==Dest succeeds");
    ASSERT_EQ_INT(bfs.edge_count, 0, "0 edges when source==dest");
    ASSERT_EQ_INT(bfs.path_length, 1, "1 vertex when source==dest");

    ASSERT_EQ_INT(bfs_shortest_path(&g, 0, 4, &bfs), BFS_NO_PATH, "Disconnected returns BFS_NO_PATH");
    ASSERT_TRUE(!bfs.found, "found is false when disconnected");

    ASSERT_EQ_INT(bfs_shortest_path(&g, 0, 5, &bfs), BFS_ERR_HIDDEN_VERTEX, "Hidden vertex rejected");
    ASSERT_EQ_INT(bfs_shortest_path(&g, 0, 99, &bfs), BFS_ERR_INVALID_VERTEX, "Invalid vertex rejected");

    ASSERT_EQ_INT(dfs_traverse_from(&g, 0, &dfs_tr), DFS_OK, "DFS from 0 succeeds");
    ASSERT_EQ_INT(dfs_tr.visit_count, 4, "Visits all 4 vertices in cyclic diamond once");
    for (i = 0; i < dfs_tr.event_count; ++i) {
        if (dfs_tr.events[i].type == DFS_EVENT_SKIP_VISITED) {
            saw_cycle_skip = true;
        }
        if (dfs_tr.events[i].type == DFS_EVENT_BACKTRACK) {
            saw_backtrack = true;
        }
    }
    ASSERT_TRUE(saw_cycle_skip, "DFS detects and safely skips cycle edge");
    ASSERT_TRUE(saw_backtrack, "DFS records backtracking");
    ASSERT_EQ_INT(dfs_traverse_from(&g, 5, &dfs_tr), DFS_ERR_HIDDEN_VERTEX, "DFS rejects hidden vertex");

    ASSERT_TRUE(dfs_find_components(&g, &comps), "Component scan succeeds");
    ASSERT_EQ_INT(comps.component_count, 2, "2 visible components");
    ASSERT_EQ_INT(comps.isolated_count, 1, "1 isolated vertex (V4)");
    ASSERT_EQ_INT(comps.component_id_of[5], -1, "Hidden vertex V5 excluded");

    graph_free(&g);
}

static void test_c07_discovery_condition_and_modes(void) {
    const Case *c = case_get_thirteenth_chime();
    GameState gs;
    char err[128];
    InspectResult ir;
    LocationActionResult ar;

    ASSERT_TRUE(game_init(&gs, c, err, sizeof(err)), "Init succeeds");
    ASSERT_EQ_INT(game_get_mode(&gs), GAME_MODE_PLAYER, "Default mode is GAME_MODE_PLAYER");
    ASSERT_TRUE(!game_shows_dsa_details(&gs), "Player mode hides DSA details");

    ASSERT_TRUE(!game_is_evidence_accessible(&gs, 6), "C07 inaccessible initially");
    ASSERT_TRUE(!game_inspect_evidence(&gs, "C07", &ir), "Direct C07 inspection blocked");
    ASSERT_TRUE(ir.blocked_by_condition, "Blocked flag set for C07");

    ASSERT_TRUE(game_perform_location_action(&gs, "ACT_ARCHIVE_DRAWER", &ar),
                "Archive drawer action succeeds");
    ASSERT_TRUE(game_is_evidence_accessible(&gs, 6), "C07 accessible after drawer search");
    ASSERT_TRUE(game_inspect_evidence(&gs, "C07", &ir), "C07 inspection succeeds after unlock");

    game_set_mode(&gs, GAME_MODE_DSA_LAB);
    ASSERT_TRUE(game_shows_dsa_details(&gs), "DSA Lab mode shows details");
    ASSERT_EQ_INT(game_count_discovered_evidence(&gs), 1, "Discovered evidence preserved on mode switch");
    game_set_mode(&gs, GAME_MODE_PLAYER);
    ASSERT_EQ_INT(game_count_discovered_evidence(&gs), 1, "Discovered evidence preserved switching back");

    game_reset(&gs);
    ASSERT_TRUE(!game_is_evidence_accessible(&gs, 6), "Reset re-locks C07");
    game_free(&gs);
}

static void test_malformed_postfix_and_case_validation(void) {
    ExprNode *root = NULL;
    char err[160];

    ASSERT_EQ_INT(expr_build_from_postfix(NULL, &root, err, sizeof(err)), EXPR_ERR_NULL, "NULL");
    ASSERT_EQ_INT(expr_build_from_postfix("", &root, err, sizeof(err)), EXPR_ERR_EMPTY, "Empty");
    ASSERT_EQ_INT(expr_build_from_postfix("   \t\n ", &root, err, sizeof(err)), EXPR_ERR_EMPTY, "Spaces");
    ASSERT_EQ_INT(expr_build_from_postfix("AND", &root, err, sizeof(err)), EXPR_ERR_UNDERFLOW, "AND alone");
    ASSERT_EQ_INT(expr_build_from_postfix("A AND", &root, err, sizeof(err)), EXPR_ERR_UNDERFLOW, "Unary AND");
    ASSERT_EQ_INT(expr_build_from_postfix("A B", &root, err, sizeof(err)), EXPR_ERR_LEFTOVER_ROOTS, "No op");
    ASSERT_EQ_INT(expr_build_from_postfix("A B C AND", &root, err, sizeof(err)), EXPR_ERR_LEFTOVER_ROOTS, "Leftover");
    ASSERT_EQ_INT(expr_build_from_postfix("A B +", &root, err, sizeof(err)), EXPR_ERR_INVALID_TOKEN, "Bad '+'");
    ASSERT_TRUE(root == NULL, "Failed builds leave root NULL");

    {
        Case bad = *case_get_thirteenth_chime();
        bad.postfix_proof_expr = "A B AND Z OR";
        ASSERT_TRUE(!case_validate(&bad, err, sizeof(err)),
                    "case_validate rejects proof expression referencing unknown link");
    }
    {
        Case bad = *case_get_thirteenth_chime();
        bad.evidence[1].id = "C01";
        ASSERT_TRUE(!case_validate(&bad, err, sizeof(err)),
                    "case_validate rejects duplicate evidence ID");
    }
    {
        Case bad = *case_get_thirteenth_chime();
        bad.contradictions[0].id = "A";
        ASSERT_TRUE(!case_validate(&bad, err, sizeof(err)),
                    "case_validate rejects cross-entity duplicate ID");
    }
    {
        Case bad = *case_get_thirteenth_chime();
        bad.dialogue_node_count = MM_MAX_DIALOGUE_NODES + 1;
        ASSERT_TRUE(!case_validate(&bad, err, sizeof(err)),
                    "case_validate rejects out-of-bounds dialogue_node_count");
    }
    {
        Case bad = *case_get_thirteenth_chime();
        bad.contradictions[0].claim_node_id = "D_NO_SUCH_NODE";
        ASSERT_TRUE(!case_validate(&bad, err, sizeof(err)),
                    "case_validate rejects contradiction with invalid dialogue node");
    }
}

static void test_graph_bfs_dfs_whatif_and_post_solve_locks(void) {
    const Case *c = case_get_thirteenth_chime();
    GameState gs;
    char err[160];
    char msg[256];
    BFSResult bfs;
    DFSComponentsResult comps;
    ConnectResult cr;
    UndoResult ur;
    VerdictResult vr;
    WhatIfLinkResult wir;
    Hypothesis hyp;
    DialogueStepResult step;
    ContradictionResult contra;
    int inc_v, c03_v, c04_v, c05_v, c06_v, c07_v, c08_v, c09_v, dev_v;
    int pre_stats_questions, pre_stats_interviews, pre_stats_contra;

    ASSERT_TRUE(game_init(&gs, c, err, sizeof(err)), "Init Chime case");
    inc_v = graph_find_vertex(&gs.graph, "INCIDENT");
    c03_v = graph_find_vertex(&gs.graph, "C03");
    c04_v = graph_find_vertex(&gs.graph, "C04");
    c05_v = graph_find_vertex(&gs.graph, "C05");
    c06_v = graph_find_vertex(&gs.graph, "C06");
    c07_v = graph_find_vertex(&gs.graph, "C07");
    c08_v = graph_find_vertex(&gs.graph, "C08");
    c09_v = graph_find_vertex(&gs.graph, "C09");
    dev_v = graph_find_vertex(&gs.graph, "S02");

    ASSERT_EQ_INT(game_find_shortest_path(&gs, "C03", "S02", &bfs),
                  BFS_ERR_HIDDEN_VERTEX, "BFS blocks hidden C03");

    inspect_all_playable_evidence(&gs);

    /* Create one unverified hypothesis before solving to verify What-if preserves it */
    ASSERT_TRUE(game_create_hypothesis(&gs, "C08", "S02", "Dev scarf", &hyp, msg, sizeof(msg)),
                "Create hypothesis before solving");

    ASSERT_TRUE(game_connect_evidence(&gs, "C03", "C04", "matches metal", &cr), "B");
    ASSERT_EQ_INT(game_find_shortest_path(&gs, "C03", "S02", &bfs), BFS_PATH_FOUND, "BFS C03->Dev");
    ASSERT_EQ_INT(bfs.path_length, 3, "Length 3");
    ASSERT_EQ_INT(bfs.path_vertices[0], c03_v, "C03");
    ASSERT_EQ_INT(bfs.path_vertices[1], c04_v, "C04");
    ASSERT_EQ_INT(bfs.path_vertices[2], dev_v, "S02(Dev)");

    ASSERT_TRUE(game_connect_evidence(&gs, "C01", "C02", "places inside", &cr), "A");
    ASSERT_TRUE(game_connect_evidence(&gs, "C08", "C09", "explains away", &cr), "E");
    ASSERT_TRUE(game_find_components(&gs, &comps), "DFS components");
    ASSERT_EQ_INT(comps.component_id_of[c08_v], comps.component_id_of[c09_v], "C08+C09 connected");
    ASSERT_TRUE(comps.component_id_of[c08_v] != comps.component_id_of[inc_v], "Scarf separate");

    ASSERT_TRUE(game_connect_evidence(&gs, "C05", "C07", "matches pitch", &cr), "D");
    ASSERT_TRUE(game_connect_evidence(&gs, "C05", "C06", "matches pitch", &cr), "C");
    ASSERT_TRUE(game_undo(&gs, &ur), "Undo C");
    ASSERT_EQ_INT(ur.updated_candidates.count, 1, "Isha stays sole candidate via D");
    ASSERT_TRUE(graph_has_edge(&gs.graph, inc_v, c05_v), "Shared INCIDENT-C05 preserved");
    ASSERT_TRUE(!graph_has_edge(&gs.graph, c05_v, c06_v), "C05-C06 removed");
    ASSERT_TRUE(graph_has_edge(&gs.graph, c05_v, c07_v), "C05-C07 preserved");

    ASSERT_TRUE(game_undo(&gs, &ur), "Undo D");
    ASSERT_EQ_INT(ur.updated_candidates.count, 2, "Dev returns");
    ASSERT_TRUE(!graph_has_edge(&gs.graph, inc_v, c05_v), "INCIDENT-C05 removed");

    ASSERT_TRUE(game_connect_evidence(&gs, "C05", "C06", "matches pitch", &cr), "C");
    {
        const char *cited[3] = {"A", "B", "C"};
        ASSERT_TRUE(game_accuse(&gs, "S03", "M01", cited, 3, &vr), "Solved with A, B, C");
    }

    pre_stats_questions = gs.stats.questions_asked;
    pre_stats_interviews = gs.stats.suspects_interviewed;
    pre_stats_contra = gs.stats.contradictions_identified;

    /* Post-solution interrogation must NOT alter state or statistics */
    {
        int s1_root = game_start_interrogation(&gs, "S01");
        ASSERT_TRUE(s1_root >= 0, "Read-only interrogation node view allowed");
        ASSERT_EQ_INT(gs.stats.suspects_interviewed, pre_stats_interviews,
                      "Post-solution interrogation does not alter interviewed count");
        ASSERT_TRUE(!game_interrogate_choose(&gs, s1_root, 0, &step),
                    "Post-solution dialogue step blocked");
        ASSERT_EQ_INT(gs.stats.questions_asked, pre_stats_questions,
                      "Post-solution questions count unchanged");
        ASSERT_TRUE(!game_interrogate_present_evidence(&gs, "S01", s1_root, "C02", &contra),
                    "Post-solution confrontation blocked");
        ASSERT_EQ_INT(gs.stats.contradictions_identified, pre_stats_contra,
                      "Post-solution contradictions count unchanged");
    }

    ASSERT_TRUE(!game_connect_evidence(&gs, "C05", "C07", "matches pitch", &cr),
                "Cannot add connection outside What-if after solving");
    ASSERT_TRUE(!game_undo(&gs, &ur), "Cannot undo outside What-if after solving");
    ASSERT_TRUE(!game_create_hypothesis(&gs, "C01", "S01", "late note", NULL, msg, sizeof(msg)),
                "Cannot add hypothesis after solving");
    ASSERT_TRUE(!game_remove_hypothesis(&gs, hyp.id, msg, sizeof(msg)),
                "Cannot remove hypothesis after solving");

    /* What-if preserves hypotheses (prohibits hypothesis edits) and restores solved state */
    ASSERT_TRUE(game_enter_whatif(&gs, msg, sizeof(msg)), "Enter What-if");
    ASSERT_TRUE(!game_create_hypothesis(&gs, "C01", "S01", "whatif note", NULL, msg, sizeof(msg)),
                "Cannot add hypothesis during What-if");
    ASSERT_TRUE(!game_remove_hypothesis(&gs, hyp.id, msg, sizeof(msg)),
                "Cannot remove hypothesis during What-if");
    ASSERT_EQ_INT(hypothesis_count(&gs.hypotheses), 1, "Hypothesis preserved in What-if");

    ASSERT_TRUE(game_whatif_remove_link(&gs, "C", &wir), "Remove C in What-if");
    ASSERT_EQ_INT(wir.updated_candidates.count, 2, "Dev returns in What-if");
    ASSERT_TRUE(game_whatif_restore_link(&gs, "D", &wir), "Enable D in What-if");
    ASSERT_EQ_INT(wir.updated_candidates.count, 1, "Isha sole candidate via D");
    ASSERT_TRUE(game_exit_whatif(&gs, msg, sizeof(msg)), "Exit What-if");

    ASSERT_TRUE(gs.solved && gs.link_accepted[2] && !gs.link_accepted[3],
                "Original solved links restored cleanly");
    ASSERT_EQ_INT(hypothesis_count(&gs.hypotheses), 1, "Original hypothesis preserved after exit");
    ASSERT_EQ_INT(gs.stats.suspects_interviewed, pre_stats_interviews,
                  "Statistics preserved after exiting What-if");

    game_free(&gs);
}

static void test_repeated_rebuild_and_memory_cleanup(void) {
    const Case *c = case_get_thirteenth_chime();
    char err[128];
    char msg[256];
    int iter;

    for (iter = 0; iter < 50; ++iter) {
        GameState gs;
        ConnectResult cr;
        UndoResult ur;
        VerdictResult vr;
        WhatIfLinkResult wir;
        const char *cited[3] = {"A", "B", "C"};

        ASSERT_TRUE(game_init(&gs, c, err, sizeof(err)), "Repeated init succeeds");
        inspect_all_playable_evidence(&gs);
        ASSERT_TRUE(game_connect_evidence(&gs, "C01", "C02", "places inside", &cr), "A");
        ASSERT_TRUE(game_connect_evidence(&gs, "C03", "C04", "matches metal", &cr), "B");
        ASSERT_TRUE(game_connect_evidence(&gs, "C05", "C06", "matches pitch", &cr), "C");
        ASSERT_TRUE(game_undo(&gs, &ur), "Undo C");
        ASSERT_TRUE(game_connect_evidence(&gs, "C05", "C06", "matches pitch", &cr), "Re-add C");
        ASSERT_TRUE(game_accuse(&gs, "S03", "M01", cited, 3, &vr), "Solve");
        ASSERT_TRUE(game_enter_whatif(&gs, msg, sizeof(msg)), "Enter what-if");
        ASSERT_TRUE(game_whatif_remove_link(&gs, "C", &wir), "Remove C");
        ASSERT_TRUE(game_exit_whatif(&gs, msg, sizeof(msg)), "Exit what-if");
        game_reset(&gs);
        game_free(&gs);
    }
}

/* ---------------- Milestone 3.5 Tests ---------------- */

static void test_dialogue_contradictions_hypotheses_and_walkthrough(void) {
    const Case *c = case_get_thirteenth_chime();
    GameState gs;
    char err[160];
    char hint[320];
    DialogueStepResult step;
    ContradictionResult cr;
    InspectResult ir;
    ConnectResult conn;
    Hypothesis h1, h2;
    BFSResult bfs;
    VerdictResult vr;
    InvestigationReport rep;
    int root;

    ASSERT_TRUE(game_init(&gs, c, err, sizeof(err)), "Init succeeds");

    root = game_start_interrogation(&gs, "S01");
    ASSERT_TRUE(!game_interrogate_choose(&gs, root, 2, &step) && step.locked,
                "C05-gated question locked before C05");
    ASSERT_TRUE(game_interrogate_choose(&gs, root, 0, &step), "Ask Mira alibi");
    ASSERT_TRUE(game_inspect_evidence(&gs, "C05", &ir), "Inspect C05");
    ASSERT_TRUE(game_interrogate_choose(&gs, root, 2, &step), "C05-gated question unlocks");

    ASSERT_TRUE(game_inspect_evidence(&gs, "C02", &ir), "Inspect C02");
    ASSERT_TRUE(game_interrogate_present_evidence(&gs, "S01", root, "C02", &cr),
                "Present C02 catches Mira K01");
    ASSERT_TRUE(c->dialogue_nodes[game_start_interrogation(&gs, "S01")].is_confrontation_node,
                "Revisiting Mira starts at confrontation node");

    ASSERT_TRUE(game_inspect_evidence(&gs, "C01", &ir), "C01");
    ASSERT_TRUE(game_inspect_evidence(&gs, "C04", &ir), "C04");
    game_interrogate_choose(&gs, game_start_interrogation(&gs, "S02"), 0, &step);
    ASSERT_TRUE(game_check_contradiction(&gs, "S02", "D_DEV_ALIBI", "C01", &cr), "K02");
    game_interrogate_choose(&gs, game_start_interrogation(&gs, "S04"), 0, &step);
    ASSERT_TRUE(game_check_contradiction(&gs, "S04", "D_KABIR_ALIBI", "C04", &cr), "K03");
    game_interrogate_choose(&gs, game_start_interrogation(&gs, "S03"), 2, &step);
    ASSERT_TRUE(game_check_contradiction(&gs, "S03", "D_ISHA_PITCH_CLAIM", "C05", &cr), "K04");

    ASSERT_EQ_INT(gs.stats.contradictions_identified, 4, "All 4 contradictions found");
    ASSERT_EQ_INT(gs.current_candidates.count, 4, "Contradictions never alter candidates");

    inspect_all_playable_evidence(&gs);
    ASSERT_TRUE(game_create_hypothesis(&gs, "C08", "S02", "Scarf theory", &h1, err, sizeof(err)), "H1");
    ASSERT_TRUE(game_create_hypothesis(&gs, "C04", "S04", "Silver theory", &h2, err, sizeof(err)), "H2");
    ASSERT_EQ_INT(gs.graph.edge_count, 0, "Hypotheses add 0 graph edges");
    ASSERT_EQ_INT(game_find_shortest_path(&gs, "C08", "S02", &bfs), BFS_NO_PATH,
                  "BFS ignores unverified hypotheses");
    ASSERT_TRUE(game_remove_hypothesis(&gs, h1.id, err, sizeof(err)), "Remove H1");

    ASSERT_TRUE(game_request_hint(&gs, hint, sizeof(hint)), "Hint works");
    ASSERT_EQ_INT(gs.stats.hints_used, 1, "1 hint used");

    ASSERT_TRUE(game_connect_evidence(&gs, "C01", "C02", "places inside", &conn), "A");
    ASSERT_TRUE(game_connect_evidence(&gs, "C03", "C04", "matches metal", &conn), "B");
    ASSERT_TRUE(game_connect_evidence(&gs, "C05", "C06", "matches pitch", &conn), "C");
    ASSERT_TRUE(game_connect_evidence(&gs, "C08", "C09", "explains away", &conn), "E");

    {
        const char *cited[4] = {"A", "B", "C", "E"};
        ASSERT_TRUE(game_accuse(&gs, "S03", "M01", cited, 4, &vr), "Primary route solves case");
    }

    game_get_report(&gs, &rep);
    ASSERT_EQ_INT(rep.total_score, 93, "Score 40+20+15+12+8+0-2 = 93 with 1 hint");
    ASSERT_TRUE(strcmp(rep.rank_title, "Master Detective") == 0, "Master Detective rank");

    game_reset(&gs);
    ASSERT_EQ_INT(hypothesis_count(&gs.hypotheses), 0, "Reset clears hypotheses");
    game_free(&gs);
}

/* ---------------- Milestone 4 JSON & Equivalence Tests ---------------- */

static void test_json_chime_load_and_equivalence(void) {
    const Case *compiled = case_get_thirteenth_chime();
    Case *loaded = NULL;
    char err[256];
    int i;

    ASSERT_TRUE(case_load_from_file("cases/chime.json", &loaded, err, sizeof(err)),
                "Load cases/chime.json successfully");
    ASSERT_TRUE(loaded != NULL, "Loaded Case pointer non-NULL");
    if (!loaded) {
        return;
    }

    ASSERT_STR_EQ(loaded->id, compiled->id, "Case ID matches");
    ASSERT_STR_EQ(loaded->title, compiled->title, "Title matches");
    ASSERT_STR_EQ(loaded->postfix_proof_expr, compiled->postfix_proof_expr, "Postfix matches");
    ASSERT_EQ_INT(loaded->location_count, compiled->location_count, "Location count matches");
    ASSERT_EQ_INT(loaded->location_action_count, compiled->location_action_count, "Action count matches");
    ASSERT_EQ_INT(loaded->suspect_count, compiled->suspect_count, "Suspect count matches");
    ASSERT_EQ_INT(loaded->evidence_count, compiled->evidence_count, "Evidence count matches");
    ASSERT_EQ_INT(loaded->link_rule_count, compiled->link_rule_count, "Link rule count matches");
    ASSERT_EQ_INT(loaded->method_count, compiled->method_count, "Method count matches");
    ASSERT_EQ_INT(loaded->dialogue_node_count, compiled->dialogue_node_count, "Dialogue count matches");
    ASSERT_EQ_INT(loaded->contradiction_count, compiled->contradiction_count, "Contradiction count matches");
    ASSERT_EQ_INT(loaded->hint_count, compiled->hint_count, "Hint count matches");

    for (i = 0; i < compiled->evidence_count; ++i) {
        ASSERT_STR_EQ(loaded->evidence[i].id, compiled->evidence[i].id, "Evidence ID matches");
        ASSERT_STR_EQ(loaded->evidence[i].title, compiled->evidence[i].title, "Evidence title matches");
        ASSERT_STR_EQ(loaded->evidence[i].text, compiled->evidence[i].text, "Evidence text matches");
        ASSERT_EQ_INT(loaded->evidence[i].location_index, compiled->evidence[i].location_index,
                      "Evidence location index matches");
        ASSERT_EQ_INT((int)loaded->evidence[i].requires_unlock,
                      (int)compiled->evidence[i].requires_unlock, "Requires unlock matches");
    }

    /* Run all 32 proof combinations on JSON-loaded case! */
    test_all_32_evidence_combinations_for_case(loaded);

    /* Run full gameplay + backup route on JSON-loaded case */
    {
        GameState gs;
        ConnectResult cr;
        VerdictResult vr;
        BFSResult bfs;

        ASSERT_TRUE(game_init(&gs, loaded, err, sizeof(err)), "game_init on JSON case succeeds");
        inspect_all_playable_evidence(&gs);
        ASSERT_TRUE(game_connect_evidence(&gs, "C01", "C02", "places inside", &cr), "JSON Link A");
        ASSERT_TRUE(game_connect_evidence(&gs, "C03", "C04", "matches metal", &cr), "JSON Link B");
        ASSERT_EQ_INT(game_find_shortest_path(&gs, "C03", "S02", &bfs), BFS_PATH_FOUND,
                      "JSON BFS C03->Dev");
        ASSERT_EQ_INT(bfs.edge_count, 2, "JSON BFS edge count 2");
        ASSERT_TRUE(game_connect_evidence(&gs, "C05", "C07", "matches pitch", &cr),
                    "JSON Link D (backup)");
        {
            const char *cited[3] = {"A", "B", "D"};
            ASSERT_TRUE(game_accuse(&gs, "S03", "M01", cited, 3, &vr),
                        "JSON backup route solves case identically");
        }
        game_free(&gs);
    }

    case_free(loaded);
}

static void test_json_invalid_inputs(void) {
    Case *c = NULL;
    char err[256];

    ASSERT_TRUE(!case_load_from_file("cases/nonexistent_case.json", &c, err, sizeof(err)),
                "Missing file rejected");
    ASSERT_TRUE(c == NULL, "Output NULL on missing file");

    ASSERT_TRUE(!case_load_from_json_string("", &c, err, sizeof(err)), "Empty JSON rejected");
    ASSERT_TRUE(!case_load_from_json_string("{bad json", &c, err, sizeof(err)), "Malformed JSON rejected");
    ASSERT_TRUE(!case_load_from_json_string("[]", &c, err, sizeof(err)), "Array root rejected");
    ASSERT_TRUE(!case_load_from_json_string("{\"id\":\"X\"}", &c, err, sizeof(err)),
                "Missing required fields rejected");

    /* Invalid proof expression reference in JSON */
    ASSERT_TRUE(!case_load_from_json_string(
        "{\"id\":\"T\",\"title\":\"T\",\"briefing\":\"B\",\"rules_text\":\"R\","
        "\"glossary_text\":\"G\",\"postfix_proof_expr\":\"A Z AND\","
        "\"locations\":[{\"id\":\"L1\",\"name\":\"Loc\",\"description\":\"D\"}],"
        "\"suspects\":[{\"id\":\"S1\",\"name\":\"Bob\",\"role\":\"R\",\"statement\":\"S\"}],"
        "\"evidence\":[{\"id\":\"E1\",\"location_id\":\"L1\",\"title\":\"T\",\"text\":\"X\"},"
        "{\"id\":\"E2\",\"location_id\":\"L1\",\"title\":\"T2\",\"text\":\"Y\"}],"
        "\"relation_labels\":[\"rel\"],"
        "\"link_rules\":[{\"id\":\"A\",\"evidence_a_id\":\"E1\",\"evidence_b_id\":\"E2\","
        "\"relation_label\":\"rel\",\"constrains_suspects\":true,"
        "\"matching_suspect_ids\":[\"S1\"],\"consequence\":\"C\"}],"
        "\"methods\":[{\"id\":\"M1\",\"name\":\"m\",\"description\":\"d\",\"is_correct\":true}]}",
        &c, err, sizeof(err)),
        "JSON with unknown link in postfix_proof_expr rejected");

    /* Oversized array check: > MM_MAX_METHODS (9 > 8) */
    ASSERT_TRUE(!case_load_from_json_string(
        "{\"id\":\"T\",\"title\":\"T\",\"briefing\":\"B\",\"rules_text\":\"R\","
        "\"glossary_text\":\"G\",\"postfix_proof_expr\":\"A\","
        "\"locations\":[{\"id\":\"L1\",\"name\":\"Loc\",\"description\":\"D\"}],"
        "\"suspects\":[{\"id\":\"S1\",\"name\":\"Bob\",\"role\":\"R\",\"statement\":\"S\"}],"
        "\"evidence\":[{\"id\":\"E1\",\"location_id\":\"L1\",\"title\":\"T\",\"text\":\"X\"},"
        "{\"id\":\"E2\",\"location_id\":\"L1\",\"title\":\"T2\",\"text\":\"Y\"}],"
        "\"relation_labels\":[\"rel\"],"
        "\"link_rules\":[{\"id\":\"A\",\"evidence_a_id\":\"E1\",\"evidence_b_id\":\"E2\","
        "\"relation_label\":\"rel\",\"constrains_suspects\":true,"
        "\"matching_suspect_ids\":[\"S1\"],\"consequence\":\"C\"}],"
        "\"methods\":["
        "{\"id\":\"M1\",\"name\":\"m\",\"description\":\"d\",\"is_correct\":true},"
        "{\"id\":\"M2\",\"name\":\"m\",\"description\":\"d\",\"is_correct\":false},"
        "{\"id\":\"M3\",\"name\":\"m\",\"description\":\"d\",\"is_correct\":false},"
        "{\"id\":\"M4\",\"name\":\"m\",\"description\":\"d\",\"is_correct\":false},"
        "{\"id\":\"M5\",\"name\":\"m\",\"description\":\"d\",\"is_correct\":false},"
        "{\"id\":\"M6\",\"name\":\"m\",\"description\":\"d\",\"is_correct\":false},"
        "{\"id\":\"M7\",\"name\":\"m\",\"description\":\"d\",\"is_correct\":false},"
        "{\"id\":\"M8\",\"name\":\"m\",\"description\":\"d\",\"is_correct\":false},"
        "{\"id\":\"M9\",\"name\":\"m\",\"description\":\"d\",\"is_correct\":false}]}",
        &c, err, sizeof(err)),
        "Oversized methods array rejected before populating fixed struct");
}

static void test_json_second_case_fixture_and_repeated_load(void) {
    Case *c2 = NULL;
    GameState gs;
    char err[256];
    InspectResult ir;
    ConnectResult cr;
    VerdictResult vr;
    ContradictionResult contra;
    DialogueStepResult step;
    int iter;

    ASSERT_TRUE(case_load_from_file("tests/fixtures/missing_sheet.json", &c2, err, sizeof(err)),
                "Load second fixture missing_sheet.json");
    ASSERT_TRUE(game_init(&gs, c2, err, sizeof(err)), "Init second case succeeds");

    /* Inspect E01..E06 */
    {
        const char *ids[6] = {"E01", "E02", "E03", "E04", "E05", "E06"};
        int i;
        for (i = 0; i < 6; ++i) {
            ASSERT_TRUE(game_inspect_evidence(&gs, ids[i], &ir), "Inspect second case card");
        }
    }

    /* Check Arun contradiction */
    ASSERT_TRUE(game_interrogate_present_evidence(&gs, "P02", game_start_interrogation(&gs, "P02"),
                                                  "E01", &contra),
                "Arun contradiction C_ARUN triggered");
    (void)step;

    /* Connect INSIDE, POUCH, FILED */
    ASSERT_TRUE(game_connect_evidence(&gs, "E01", "E02", "places inside", &cr), "INSIDE");
    ASSERT_EQ_INT(cr.updated_candidates.count, 2, "Nila, Arun remain");
    ASSERT_TRUE(game_connect_evidence(&gs, "E03", "E04", "handled pouch", &cr), "POUCH");
    ASSERT_EQ_INT(cr.updated_candidates.count, 1, "Arun alone remains");
    ASSERT_TRUE(!cr.proof_currently_satisfied, "FILED still missing for proof expression");

    ASSERT_TRUE(game_connect_evidence(&gs, "E05", "E06", "proves filing", &cr), "FILED");
    ASSERT_TRUE(cr.proof_currently_satisfied, "INSIDE POUCH AND FILED AND satisfied");

    {
        const char *cited[3] = {"INSIDE", "POUCH", "FILED"};
        ASSERT_TRUE(game_accuse(&gs, "P02", "M1", cited, 3, &vr),
                    "Second case solved for Arun with supplementary booklet");
    }
    ASSERT_TRUE(game_inspect_evidence(&gs, "E07", &ir), "Second case epilogue unlocked");

    game_free(&gs);
    case_free(c2);

    /* Repeated load & cleanup cycle */
    for (iter = 0; iter < 30; ++iter) {
        Case *tmp = NULL;
        GameState tmp_gs;
        ASSERT_TRUE(case_load_from_file("cases/chime.json", &tmp, err, sizeof(err)), "Repeated JSON load");
        ASSERT_TRUE(game_init(&tmp_gs, tmp, err, sizeof(err)), "Repeated JSON game_init");
        game_free(&tmp_gs);
        case_free(tmp);
    }
}

int main(void) {
    printf("Running MysteryMesh Milestone 4 C unit test suite...\n");

    test_all_32_evidence_combinations_for_case(case_get_thirteenth_chime());
    test_hash_table_and_dynamic_prime();
    test_stack_overflow_and_underflow();
    test_graph_primitives_and_circular_queue();
    test_bfs_and_dfs_edge_cases();
    test_c07_discovery_condition_and_modes();
    test_malformed_postfix_and_case_validation();
    test_graph_bfs_dfs_whatif_and_post_solve_locks();
    test_repeated_rebuild_and_memory_cleanup();
    test_dialogue_contradictions_hypotheses_and_walkthrough();

    test_json_chime_load_and_equivalence();
    test_json_invalid_inputs();
    test_json_second_case_fixture_and_repeated_load();

    printf("Tests run: %d | Passed: %d | Failed: %d\n",
           g_tests_run, g_tests_run - g_tests_failed, g_tests_failed);

    return (g_tests_failed == 0) ? 0 : 1;
}
