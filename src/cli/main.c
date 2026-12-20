#include "../core/bfs.h"
#include "../core/case_chime.h"
#include "../core/case_model.h"
#include "../core/deduction.h"
#include "../core/dfs.h"
#include "../core/dialogue.h"
#include "../core/expression.h"
#include "../core/game.h"
#include "../core/graph.h"
#include "../core/hash.h"
#include "../core/hypothesis.h"
#include "../core/queue.h"
#include "../core/stack.h"
#include "../core/stats.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void trim_whitespace(char *s) {
    size_t len;
    size_t start = 0;
    if (!s) {
        return;
    }
    len = strlen(s);
    while (start < len && isspace((unsigned char)s[start])) {
        start++;
    }
    while (len > start && isspace((unsigned char)s[len - 1])) {
        len--;
    }
    if (start > 0 && len > start) {
        memmove(s, s + start, len - start);
    }
    s[len - start] = '\0';
}

static void to_upper_inplace(char *s) {
    size_t i;
    if (!s) {
        return;
    }
    for (i = 0; s[i] != '\0'; ++i) {
        s[i] = (char)toupper((unsigned char)s[i]);
    }
}

static bool read_line(const char *prompt, char *buf, size_t cap) {
    if (prompt) {
        printf("%s", prompt);
        fflush(stdout);
    }
    if (!fgets(buf, (int)cap, stdin)) {
        return false;
    }
    trim_whitespace(buf);
    return true;
}

static bool read_int_in_range(const char *prompt, int min_val, int max_val, int *out) {
    char buf[64];
    char *endptr = NULL;
    long val;

    if (!read_line(prompt, buf, sizeof(buf))) {
        return false;
    }
    if (buf[0] == '\0') {
        return false;
    }
    val = strtol(buf, &endptr, 10);
    if (endptr == buf || *endptr != '\0' || val < min_val || val > max_val) {
        return false;
    }
    *out = (int)val;
    return true;
}

static void print_divider(void) {
    printf("------------------------------------------------------------------------\n");
}

static void print_hash_trace(const HashProbeTrace *t) {
    size_t i;
    if (!t) {
        return;
    }
    printf("  [Hash Trace] key='%s' | h1=%lu, h2=%lu (cap=%lu) | probes=%lu | collisions=%lu | %s\n",
           t->key,
           (unsigned long)t->h1,
           (unsigned long)t->h2,
           (unsigned long)t->capacity,
           (unsigned long)t->total_probes,
           (unsigned long)t->collisions,
           t->hit ? "HIT" : "MISS");
    printf("  Probe sequence: ");
    for (i = 0; i < t->probes_recorded; ++i) {
        printf("%s%lu", (i > 0 ? " -> " : ""), (unsigned long)t->probe_indices[i]);
    }
    printf("\n");
}

static void print_eval_trace(const ExprEvalTrace *et) {
    int i;
    if (!et) {
        return;
    }
    printf("  [Postorder Eval] ");
    for (i = 0; i < et->step_count; ++i) {
        printf("%s%s:%s",
               (i > 0 ? " -> " : ""),
               et->steps[i].token,
               et->steps[i].value ? "T" : "F");
    }
    printf(" => %s\n", et->final_result ? "COMPLETE (TRUE)" : "INCOMPLETE (FALSE)");
}

static void print_candidate_names(const Case *c, const SuspectSet *set) {
    int i;
    bool first = true;
    printf("  Consistent suspects (%d/%d): ", set->count, c->suspect_count);
    if (set->count == 0) {
        printf("(none)\n");
        return;
    }
    for (i = 0; i < c->suspect_count; ++i) {
        if (suspect_set_contains(set, i)) {
            printf("%s%s [%s]", (first ? "" : ", "), c->suspects[i].name, c->suspects[i].id);
            first = false;
        }
    }
    printf("\n");
}

static void print_investigation_report(const GameState *gs) {
    InvestigationReport rep;
    const InvestigationStats *st = &gs->stats;
    long elapsed = stats_get_elapsed_seconds(st);
    long mins = elapsed / 60;
    long secs = elapsed % 60;

    game_get_report(gs, &rep);
    print_divider();
    printf("INVESTIGATION STATISTICS & SCORE REPORT\n");
    print_divider();
    printf("  Duration:                     %ldm %02lds\n", mins, secs);
    printf("  Evidence discovered:          %d / %d\n",
           st->evidence_discovered, st->playable_evidence_total);
    printf("  Unique suspects interviewed:  %d / %d\n",
           st->suspects_interviewed, st->total_suspects);
    printf("  Questions asked:              %d\n", st->questions_asked);
    printf("  Contradictions identified:    %d / %d\n",
           st->contradictions_identified, st->total_contradictions);
    printf("  Valid connections:            %d\n", st->valid_connections);
    printf("  Incorrect connection tries:   %d\n", st->incorrect_connection_attempts);
    printf("  Hypotheses created:           %d\n", st->hypotheses_created);
    printf("  Accusation attempts:          %d\n", st->accusation_attempts);
    printf("  Hints used:                   %d\n", st->hints_used);
    printf("\nDeterministic Score Breakdown:\n");
    printf("  Case solved base:             +%d\n", rep.base_score);
    printf("  Evidence coverage (max 20):   +%d\n", rep.evidence_score);
    printf("  Contradictions (max 15):      +%d\n", rep.contradiction_score);
    printf("  Suspect interviews (max 12):  +%d\n", rep.interview_score);
    printf("  Red herring explained:        +%d\n", rep.red_herring_score);
    printf("  Precision bonus:              +%d\n", rep.precision_score);
    printf("  Penalties (errors/hints):     -%d\n", rep.penalty_points);
    printf("  TOTAL SCORE:                  %d / 100 (%s)\n",
           rep.total_score, rep.rank_title);
}

static void show_briefing(const GameState *gs) {
    const Case *c = gs->case_data;
    print_divider();
    printf("%s\n", c->title);
    print_divider();
    printf("%s\n\n%s\n", c->briefing, c->rules_text);
}

static void show_suspects(const GameState *gs) {
    const Case *c = gs->case_data;
    int i;
    print_divider();
    printf("SUSPECT DOSSIERS\n");
    print_divider();
    for (i = 0; i < c->suspect_count; ++i) {
        const Suspect *s = &c->suspects[i];
        if (game_shows_dsa_details(gs)) {
            bool consistent = suspect_set_contains(&gs->current_candidates, i);
            printf("[%s] %-6s (%-15s) | %s | Interviewed: %s\n",
                   s->id, s->name, s->role,
                   consistent ? "Consistent with active links" : "Ruled out by active links",
                   gs->dialogue.suspect_interviewed[i] ? "Yes" : "No");
        } else {
            printf("[%s] %-6s (%-15s) | Interviewed: %s\n",
                   s->id, s->name, s->role,
                   gs->dialogue.suspect_interviewed[i] ? "Yes" : "No");
        }
        if (s->background) {
            printf("      Background: %s\n", s->background);
        }
        if (s->alibi_summary) {
            printf("      Alibi:      %s\n", s->alibi_summary);
        }
        printf("      Statement:  %s\n", s->statement);
    }
}

static void case_and_suspects_submenu(const GameState *gs) {
    int choice = -1;
    while (1) {
        print_divider();
        printf("CASE BRIEFING & SUSPECTS\n");
        print_divider();
        printf("  1. View case briefing & rules\n");
        printf("  2. View academy glossary\n");
        printf("  3. View suspect dossiers\n");
        printf("  0. Back to main menu\n");
        if (!read_int_in_range("Choose option: ", 0, 3, &choice) || choice == 0) {
            return;
        }
        if (choice == 1) {
            show_briefing(gs);
        } else if (choice == 2) {
            print_divider();
            printf("%s\n", gs->case_data->glossary_text);
        } else if (choice == 3) {
            show_suspects(gs);
        }
    }
}

static void inspect_evidence_flow(GameState *gs, const char *preset_id) {
    char id_buf[32];
    InspectResult res;
    const Case *c = gs->case_data;

    if (preset_id) {
        snprintf(id_buf, sizeof(id_buf), "%s", preset_id);
    } else {
        int i;
        print_divider();
        printf("INSPECT EVIDENCE\n");
        print_divider();
        printf("Accessible records (enter ID like C01, or 0 to cancel):\n");
        for (i = 0; i < c->evidence_count; ++i) {
            const Evidence *ev = &c->evidence[i];
            if (!game_is_evidence_accessible(gs, i)) {
                continue;
            }
            printf("  [%s] %-26s (%s) %s\n",
                   ev->id,
                   ev->title,
                   c->locations[ev->location_index].name,
                   gs->evidence_discovered[i] ? "[Collected]" : "[Uninspected]");
        }
        if (!read_line("Evidence ID: ", id_buf, sizeof(id_buf)) || strcmp(id_buf, "0") == 0) {
            return;
        }
    }

    to_upper_inplace(id_buf);
    if (game_inspect_evidence(gs, id_buf, &res)) {
        const Evidence *ev = &c->evidence[res.evidence_index];
        printf("\n[%s] %s (%s)\n",
               ev->id, ev->title, c->locations[ev->location_index].name);
        printf("Record: %s\n", ev->text);
        if (game_shows_dsa_details(gs)) {
            print_hash_trace(&res.hash_trace);
        }
    } else {
        printf("\n%s\n", res.message);
        if (game_shows_dsa_details(gs)) {
            print_hash_trace(&res.hash_trace);
        }
    }
}

static void explore_locations(GameState *gs) {
    const Case *c = gs->case_data;
    int i;
    int choice;
    int loc_idx;
    int card_indices[MM_MAX_EVIDENCE];
    int action_indices[MM_MAX_LOCATION_ACTIONS];
    int card_count = 0;
    int action_count = 0;
    int total_options;
    int pick;

    print_divider();
    printf("LOCATIONS\n");
    print_divider();
    for (i = 0; i < c->location_count; ++i) {
        printf("  %d. %s - %s\n", i + 1, c->locations[i].name, c->locations[i].description);
    }
    printf("  0. Back\n");

    if (!read_int_in_range("Choose location number: ", 0, c->location_count, &choice) || choice == 0) {
        return;
    }

    loc_idx = choice - 1;
    printf("\n--- %s ---\n", c->locations[loc_idx].name);
    for (i = 0; i < c->evidence_count; ++i) {
        const Evidence *ev = &c->evidence[i];
        if (ev->location_index != loc_idx || !game_is_evidence_accessible(gs, i)) {
            continue;
        }
        card_indices[card_count++] = i;
        printf("  %d. [%s] %s %s\n",
               card_count,
               ev->id,
               ev->title,
               gs->evidence_discovered[i] ? "[Collected]" : "[Uninspected]");
    }

    for (i = 0; i < c->location_action_count; ++i) {
        const LocationAction *act = &c->location_actions[i];
        if (act->location_index != loc_idx) {
            continue;
        }
        action_indices[action_count++] = i;
        printf("  %d. [Search] %s %s\n",
               card_count + action_count,
               act->label,
               gs->action_completed[i] ? "[Searched]" : "[New area]");
    }

    total_options = card_count + action_count;
    if (total_options == 0) {
        printf("No inspectable records here.\n");
        return;
    }

    printf("  0. Return without inspecting\n");
    if (read_int_in_range("Choose option number (or 0): ", 0, total_options, &pick) && pick > 0) {
        if (pick <= card_count) {
            inspect_evidence_flow(gs, c->evidence[card_indices[pick - 1]].id);
        } else {
            int act_idx = action_indices[pick - card_count - 1];
            LocationActionResult act_res;
            if (game_perform_location_action(gs, c->location_actions[act_idx].id, &act_res)) {
                printf("\n%s\n", act_res.message);
                for (i = 0; i < c->evidence_count; ++i) {
                    const Evidence *ev = &c->evidence[i];
                    if (ev->location_index == loc_idx && ev->requires_unlock &&
                        ev->unlock_action_id &&
                        strcmp(ev->unlock_action_id, c->location_actions[act_idx].id) == 0) {
                        printf("Unlocked record: [%s] %s\n", ev->id, ev->title);
                        inspect_evidence_flow(gs, ev->id);
                    }
                }
            } else {
                printf("\n%s\n", act_res.message);
            }
        }
    }
}

static void show_collected_evidence(const GameState *gs) {
    const Case *c = gs->case_data;
    int i;
    int count = 0;
    print_divider();
    printf("COLLECTED EVIDENCE (%d)\n", game_count_discovered_evidence(gs));
    print_divider();
    for (i = 0; i < c->evidence_count; ++i) {
        if (gs->evidence_discovered[i]) {
            const Evidence *ev = &c->evidence[i];
            printf("[%s] %s (%s)%s\n",
                   ev->id, ev->title, c->locations[ev->location_index].name,
                   ev->is_epilogue ? " [EPILOGUE]" : "");
            printf("      %s\n", ev->text);
            count++;
        }
    }
    if (count == 0) {
        printf("You have not collected any evidence yet. Explore locations or inspect cards first.\n");
    }
}

static void locations_and_evidence_submenu(GameState *gs) {
    int choice = -1;
    while (1) {
        print_divider();
        printf("LOCATIONS & EVIDENCE\n");
        print_divider();
        printf("  1. Explore locations\n");
        printf("  2. Inspect evidence by ID\n");
        printf("  3. View collected evidence (%d)\n", game_count_discovered_evidence(gs));
        printf("  0. Back to main menu\n");
        if (!read_int_in_range("Choose option: ", 0, 3, &choice) || choice == 0) {
            return;
        }
        if (choice == 1) {
            explore_locations(gs);
        } else if (choice == 2) {
            inspect_evidence_flow(gs, NULL);
        } else if (choice == 3) {
            show_collected_evidence(gs);
        }
    }
}

static void question_suspect_flow(GameState *gs) {
    const Case *c = gs->case_data;
    int i;
    int pick_suspect;
    int cur_node;
    const Suspect *s;

    print_divider();
    printf("QUESTION A SUSPECT\n");
    print_divider();
    for (i = 0; i < c->suspect_count; ++i) {
        printf("  %d. [%s] %s (%s)%s\n",
               i + 1, c->suspects[i].id, c->suspects[i].name, c->suspects[i].role,
               gs->dialogue.suspect_confronted[i] ? " [Confronted]" : "");
    }
    printf("  0. Back\n");
    if (!read_int_in_range("Choose suspect number: ", 0, c->suspect_count, &pick_suspect) ||
        pick_suspect == 0) {
        return;
    }

    s = &c->suspects[pick_suspect - 1];
    cur_node = game_start_interrogation(gs, s->id);
    if (cur_node < 0) {
        printf("No dialogue available for %s.\n", s->name);
        return;
    }

    while (1) {
        const DialogueNode *dn = &c->dialogue_nodes[cur_node];
        int choice = -1;
        int present_opt = dn->choice_count + 1;

        print_divider();
        printf("INTERROGATING: %s (%s)%s\n",
               s->name, s->role,
               dn->is_confrontation_node ? " [CONFRONTED]" : "");
        if (game_shows_dsa_details(gs)) {
            printf("  [Dialogue Node: %s]\n", dn->id);
        }
        printf("\n%s: %s\n", s->name, dn->speaker_line);
        if (dn->finding_note) {
            printf("  [Note recorded] %s\n", dn->finding_note);
        }

        printf("\nQuestions:\n");
        for (i = 0; i < dn->choice_count; ++i) {
            const DialogueChoice *ch = &dn->choices[i];
            bool unlocked = dialogue_is_choice_unlocked(
                c, &gs->dialogue, gs->evidence_discovered, gs->link_accepted, ch);
            if (unlocked) {
                printf("  %d. %s\n", i + 1, ch->label);
            } else {
                printf("  %d. [LOCKED] %s (%s)\n",
                       i + 1, ch->label,
                       ch->locked_hint ? ch->locked_hint : "Requires further evidence");
            }
        }
        printf("  %d. Present discovered evidence to %s\n", present_opt, s->name);
        printf("  0. End conversation\n");

        if (!read_int_in_range("Choose action: ", 0, present_opt, &choice) || choice == 0) {
            return;
        }

        if (choice == present_opt) {
            int collected[MM_MAX_EVIDENCE];
            int collected_count = 0;
            int pick_ev;
            ContradictionResult cr;

            printf("\nCollected evidence to present:\n");
            for (i = 0; i < c->evidence_count; ++i) {
                if (gs->evidence_discovered[i] && !c->evidence[i].is_epilogue) {
                    collected[collected_count++] = i;
                    printf("  %d. [%s] %s\n", collected_count, c->evidence[i].id, c->evidence[i].title);
                }
            }
            if (collected_count == 0) {
                printf("  You have not discovered any evidence yet.\n");
                continue;
            }
            printf("  0. Cancel\n");
            if (!read_int_in_range("Select evidence number: ", 0, collected_count, &pick_ev) ||
                pick_ev == 0) {
                continue;
            }

            if (game_interrogate_present_evidence(
                    gs, s->id, cur_node, c->evidence[collected[pick_ev - 1]].id, &cr)) {
                printf("\n>>> %s\n", cr.message);
                if (cr.unlocked_node_index >= 0) {
                    cur_node = cr.unlocked_node_index;
                }
            } else {
                printf("\n%s\n", cr.message);
            }
        } else {
            DialogueStepResult step;
            if (game_interrogate_choose(gs, cur_node, choice - 1, &step)) {
                cur_node = step.next_node_index;
            } else {
                printf("\n%s\n", step.message);
            }
        }
    }
}

static void detect_contradiction_flow(GameState *gs) {
    const Case *c = gs->case_data;
    int claim_nodes[MM_MAX_DIALOGUE_NODES];
    int claim_suspect_idx[MM_MAX_DIALOGUE_NODES];
    int claim_count = 0;
    int ev_list[MM_MAX_EVIDENCE];
    int ev_count = 0;
    int i, j, pick_claim, pick_ev;
    ContradictionResult cr;

    print_divider();
    printf("CONTRADICTION DETECTION\n");
    print_divider();
    printf("Compare a suspect's recorded statement against a discovered evidence card.\n");

    for (i = 0; i < c->dialogue_node_count; ++i) {
        const DialogueNode *dn = &c->dialogue_nodes[i];
        if (gs->dialogue.node_visited[i] && dn->finding_note && !dn->is_confrontation_node) {
            int s_idx = -1;
            for (j = 0; j < c->suspect_count; ++j) {
                if (strcmp(c->suspects[j].id, dn->suspect_id) == 0) {
                    s_idx = j;
                    break;
                }
            }
            if (s_idx >= 0) {
                claim_nodes[claim_count] = i;
                claim_suspect_idx[claim_count] = s_idx;
                claim_count++;
                printf("  %d. [%s] %s: %s\n",
                       claim_count, c->suspects[s_idx].name, dn->id, dn->finding_note);
            }
        }
    }

    if (claim_count == 0) {
        printf("You haven't recorded any suspect statements yet. Question suspects first.\n");
        return;
    }
    printf("  0. Cancel\n");
    if (!read_int_in_range("Select suspect statement number: ", 0, claim_count, &pick_claim) ||
        pick_claim == 0) {
        return;
    }

    printf("\nDiscovered evidence cards:\n");
    for (i = 0; i < c->evidence_count; ++i) {
        if (gs->evidence_discovered[i] && !c->evidence[i].is_epilogue) {
            ev_list[ev_count++] = i;
            printf("  %d. [%s] %s\n", ev_count, c->evidence[i].id, c->evidence[i].title);
        }
    }
    if (ev_count == 0) {
        printf("No evidence discovered yet.\n");
        return;
    }
    printf("  0. Cancel\n");
    if (!read_int_in_range("Select contradicting evidence number: ", 0, ev_count, &pick_ev) ||
        pick_ev == 0) {
        return;
    }

    if (game_check_contradiction(
            gs,
            c->suspects[claim_suspect_idx[pick_claim - 1]].id,
            c->dialogue_nodes[claim_nodes[pick_claim - 1]].id,
            c->evidence[ev_list[pick_ev - 1]].id,
            &cr)) {
        printf("\n>>> %s\n", cr.message);
        if (cr.unlocked_node_index >= 0) {
            printf("Updated statement from %s: %s\n",
                   c->suspects[claim_suspect_idx[pick_claim - 1]].name,
                   c->dialogue_nodes[cr.unlocked_node_index].speaker_line);
        }
        printf("Note: Catching a suspect lying reveals a secret, not automatic guilt.\n");
    } else {
        printf("\n%s\n", cr.message);
    }
}

static void show_uncovered_findings(const GameState *gs) {
    const Case *c = gs->case_data;
    int i;
    int note_count = 0;
    int contra_count = 0;

    print_divider();
    printf("UNCOVERED INTERROGATION FINDINGS & CONTRADICTIONS\n");
    print_divider();
    printf("Dialogue notes:\n");
    for (i = 0; i < c->dialogue_node_count; ++i) {
        if (gs->dialogue.node_visited[i] && c->dialogue_nodes[i].finding_note) {
            printf("  - [%s] %s\n",
                   c->dialogue_nodes[i].suspect_id,
                   c->dialogue_nodes[i].finding_note);
            note_count++;
        }
    }
    if (note_count == 0) {
        printf("  (none yet)\n");
    }

    printf("\nConfirmed contradictions (%d/%d):\n",
           gs->stats.contradictions_identified, c->contradiction_count);
    for (i = 0; i < c->contradiction_count; ++i) {
        if (gs->dialogue.contradiction_found[i]) {
            const ContradictionRule *cr = &c->contradictions[i];
            printf("  [%s] (%s vs %s): %s\n",
                   cr->id, cr->suspect_id, cr->evidence_id, cr->finding_text);
            contra_count++;
        }
    }
    if (contra_count == 0) {
        printf("  (none confirmed yet)\n");
    }
}

static void interrogation_submenu(GameState *gs) {
    int choice = -1;
    while (1) {
        print_divider();
        printf("INTERROGATION & CONTRADICTIONS\n");
        print_divider();
        printf("  1. Question a suspect (dialogue tree + present evidence)\n");
        printf("  2. Detect statement contradiction\n");
        printf("  3. View uncovered findings & contradictions (%d/%d)\n",
               gs->stats.contradictions_identified,
               gs->case_data->contradiction_count);
        printf("  0. Back to main menu\n");
        if (!read_int_in_range("Choose option: ", 0, 3, &choice) || choice == 0) {
            return;
        }
        if (choice == 1) {
            question_suspect_flow(gs);
        } else if (choice == 2) {
            detect_contradiction_flow(gs);
        } else if (choice == 3) {
            show_uncovered_findings(gs);
        }
    }
}

static void connect_evidence_flow(GameState *gs) {
    const Case *c = gs->case_data;
    int collected[MM_MAX_EVIDENCE];
    int collected_count = 0;
    int i, pick_a, pick_b, pick_rel;
    ConnectResult res;

    print_divider();
    printf("CONNECT EVIDENCE\n");
    print_divider();

    for (i = 0; i < c->evidence_count; ++i) {
        if (gs->evidence_discovered[i] && !c->evidence[i].is_epilogue) {
            collected[collected_count++] = i;
            printf("  %d. [%s] %s\n", collected_count, c->evidence[i].id, c->evidence[i].title);
        }
    }

    if (collected_count < 2) {
        printf("Collect at least 2 evidence cards before creating a connection.\n");
        return;
    }
    printf("  0. Cancel\n");

    if (!read_int_in_range("Select first card number: ", 0, collected_count, &pick_a) || pick_a == 0) {
        return;
    }
    if (!read_int_in_range("Select second card number: ", 0, collected_count, &pick_b) || pick_b == 0) {
        return;
    }

    printf("\nRelationship labels:\n");
    for (i = 0; i < c->relation_count; ++i) {
        printf("  %d. %s\n", i + 1, c->relation_labels[i]);
    }
    printf("  0. Cancel\n");
    if (!read_int_in_range("Select relationship number: ", 0, c->relation_count, &pick_rel) || pick_rel == 0) {
        return;
    }

    if (game_connect_evidence(gs,
                              c->evidence[collected[pick_a - 1]].id,
                              c->evidence[collected[pick_b - 1]].id,
                              c->relation_labels[pick_rel - 1],
                              &res)) {
        printf("\n%s\n", res.message);
        if (game_shows_dsa_details(gs)) {
            print_candidate_names(c, &res.updated_candidates);
            print_eval_trace(&res.eval_trace);
        }
    } else {
        printf("\nConnection rejected: %s\n", res.message);
    }
}

static void create_hypothesis_flow(GameState *gs) {
    const Case *c = gs->case_data;
    int collected[MM_MAX_EVIDENCE];
    int collected_count = 0;
    int i, pick_ev, pick_susp;
    char note_buf[MM_HYPOTHESIS_NOTE_MAX];
    char err_buf[160];
    Hypothesis created;

    print_divider();
    printf("CREATE TENTATIVE HYPOTHESIS (Unverified)\n");
    print_divider();

    for (i = 0; i < c->evidence_count; ++i) {
        if (gs->evidence_discovered[i] && !c->evidence[i].is_epilogue) {
            collected[collected_count++] = i;
            printf("  %d. [%s] %s\n", collected_count, c->evidence[i].id, c->evidence[i].title);
        }
    }
    if (collected_count == 0) {
        printf("Discover at least 1 evidence card before recording a hypothesis.\n");
        return;
    }
    printf("  0. Cancel\n");
    if (!read_int_in_range("Select evidence number: ", 0, collected_count, &pick_ev) || pick_ev == 0) {
        return;
    }

    printf("\nSuspects:\n");
    for (i = 0; i < c->suspect_count; ++i) {
        printf("  %d. [%s] %s\n", i + 1, c->suspects[i].id, c->suspects[i].name);
    }
    printf("  0. Cancel\n");
    if (!read_int_in_range("Select suspect number: ", 0, c->suspect_count, &pick_susp) || pick_susp == 0) {
        return;
    }

    if (!read_line("Short hypothesis note: ", note_buf, sizeof(note_buf))) {
        return;
    }

    if (game_create_hypothesis(gs,
                               c->evidence[collected[pick_ev - 1]].id,
                               c->suspects[pick_susp - 1].id,
                               note_buf,
                               &created,
                               err_buf, sizeof(err_buf))) {
        printf("Recorded unverified hypothesis [H%02d]: %s -> %s (%s)\n",
               created.id, created.evidence_id, created.suspect_id, created.note);
        printf("(Note: Hypotheses help organize thoughts and do not affect deductions or verdicts.)\n");
    } else {
        printf("Failed: %s\n", err_buf);
    }
}

static void remove_hypothesis_flow(GameState *gs) {
    const Hypothesis *cur = gs->hypotheses.head;
    int id_to_remove = 0;
    char err_buf[160];

    print_divider();
    printf("REMOVE TENTATIVE HYPOTHESIS\n");
    print_divider();
    if (!cur) {
        printf("No tentative hypotheses recorded.\n");
        return;
    }
    while (cur != NULL) {
        printf("  [H%02d] %s -> %s: %s\n",
               cur->id, cur->evidence_id, cur->suspect_id, cur->note);
        cur = cur->next;
    }
    if (!read_int_in_range("Enter hypothesis number to remove (e.g. 1 for H01, or 0 to cancel): ",
                           0, 9999, &id_to_remove) || id_to_remove == 0) {
        return;
    }
    if (game_remove_hypothesis(gs, id_to_remove, err_buf, sizeof(err_buf))) {
        printf("Removed hypothesis H%02d.\n", id_to_remove);
    } else {
        printf("%s\n", err_buf);
    }
}

static void show_separated_board(GameState *gs) {
    const Case *c = gs->case_data;
    const Hypothesis *hyp = gs->hypotheses.head;
    int i;
    int count;

    print_divider();
    printf("EVIDENCE BOARD SUMMARY (Categorized)\n");
    print_divider();

    printf("1. VALIDATED EVIDENCE CONNECTIONS (Proof-bearing):\n");
    count = 0;
    for (i = 0; i < c->link_rule_count; ++i) {
        if (gs->link_accepted[i] && c->link_rules[i].constrains_suspects) {
            const LinkRule *r = &c->link_rules[i];
            printf("   [%s] %s + %s (%s): %s\n",
                   r->id, r->evidence_a_id, r->evidence_b_id, r->relation_label, r->consequence);
            count++;
        }
    }
    if (count == 0) {
        printf("   (none yet)\n");
    }

    printf("\n2. EXPLAINED MISLEADING EVIDENCE (Non-eliminating):\n");
    count = 0;
    for (i = 0; i < c->link_rule_count; ++i) {
        if (gs->link_accepted[i] && !c->link_rules[i].constrains_suspects) {
            const LinkRule *r = &c->link_rules[i];
            printf("   [%s] %s + %s (%s): %s\n",
                   r->id, r->evidence_a_id, r->evidence_b_id, r->relation_label, r->consequence);
            count++;
        }
    }
    if (count == 0) {
        printf("   (none yet)\n");
    }

    printf("\n3. CONFIRMED CONTRADICTIONS:\n");
    count = 0;
    for (i = 0; i < c->contradiction_count; ++i) {
        if (gs->dialogue.contradiction_found[i]) {
            const ContradictionRule *cr = &c->contradictions[i];
            printf("   [%s] %s vs %s: %s\n",
                   cr->id, cr->suspect_id, cr->evidence_id, cr->finding_text);
            count++;
        }
    }
    if (count == 0) {
        printf("   (none yet)\n");
    }

    printf("\n4. UNVERIFIED PLAYER HYPOTHESES (Personal notes only):\n");
    if (!hyp) {
        printf("   (none recorded)\n");
    } else {
        while (hyp != NULL) {
            printf("   [H%02d] %s -> %s: %s\n",
                   hyp->id, hyp->evidence_id, hyp->suspect_id, hyp->note);
            hyp = hyp->next;
        }
    }

    if (game_shows_dsa_details(gs)) {
        ExprEvalTrace et;
        printf("\n[DSA Lab] Cumulative Candidate Intersection & Proof Tree:\n");
        print_candidate_names(c, &gs->current_candidates);
        (void)game_is_proof_satisfied_now(gs, &et);
        print_eval_trace(&et);
    }
}

static void undo_last_connection(GameState *gs) {
    UndoResult res;
    print_divider();
    printf("UNDO LAST CONNECTION\n");
    print_divider();
    if (game_undo(gs, &res)) {
        printf("%s\n", res.message);
        if (game_shows_dsa_details(gs)) {
            print_candidate_names(gs->case_data, &res.updated_candidates);
            print_eval_trace(&res.eval_trace);
        }
    } else {
        printf("%s\n", res.message);
    }
}

static void evidence_board_submenu(GameState *gs) {
    int choice = -1;
    while (1) {
        print_divider();
        printf("EVIDENCE BOARD & HYPOTHESES\n");
        print_divider();
        printf("  1. Connect two evidence cards\n");
        printf("  2. View board summary (Valid Links / Misleading / Contradictions / Hypotheses)\n");
        printf("  3. Create tentative hypothesis\n");
        printf("  4. Remove tentative hypothesis\n");
        printf("  5. Undo last validated connection\n");
        printf("  6. Request non-spoiling case hint\n");
        printf("  0. Back to main menu\n");
        if (!read_int_in_range("Choose option: ", 0, 6, &choice) || choice == 0) {
            return;
        }
        if (choice == 1) {
            connect_evidence_flow(gs);
        } else if (choice == 2) {
            show_separated_board(gs);
        } else if (choice == 3) {
            create_hypothesis_flow(gs);
        } else if (choice == 4) {
            remove_hypothesis_flow(gs);
        } else if (choice == 5) {
            undo_last_connection(gs);
        } else if (choice == 6) {
            char hint_buf[320];
            if (game_request_hint(gs, hint_buf, sizeof(hint_buf))) {
                printf("\n[Case Hint] %s\n", hint_buf);
            }
        }
    }
}

static void show_investigation_graph(const GameState *gs) {
    const Graph *g = &gs->graph;
    int i;
    bool dsa = game_shows_dsa_details(gs);

    print_divider();
    printf("INVESTIGATION GRAPH (%d visible vertices, %d validated edges)\n",
           graph_visible_vertex_count(g), g->edge_count);
    print_divider();

    for (i = 0; i < g->vertex_count; ++i) {
        const GraphVertex *v = &g->vertices[i];
        const GraphAdjNode *adj;
        bool has_visible_adj = false;

        if (!v->visible) {
            continue;
        }

        if (dsa) {
            printf("  [v%d | %-8s] %-8s (%s)\n",
                   v->index, graph_vertex_type_name(v->type), v->id, v->name);
        } else {
            printf("  [%-8s] %-8s (%s)\n",
                   graph_vertex_type_name(v->type), v->id, v->name);
        }

        adj = g->adj_lists[i];
        while (adj != NULL) {
            const GraphVertex *dst = &g->vertices[adj->dest_vertex];
            if (dst->visible) {
                printf("      --(%s)--> %s (%s)\n",
                       adj->label, dst->id, dst->name);
                has_visible_adj = true;
            }
            adj = adj->next;
        }
        if (!has_visible_adj) {
            printf("      (no validated connections yet)\n");
        }
    }
}

static void show_adjacency_lists(const GameState *gs) {
    const Graph *g = &gs->graph;
    int i;

    print_divider();
    printf("GRAPH ADJACENCY LISTS (Undirected Singly Linked Lists)\n");
    print_divider();
    printf("Total vertices: %d (visible: %d) | Undirected edges: %d\n",
           g->vertex_count, graph_visible_vertex_count(g), g->edge_count);

    for (i = 0; i < g->vertex_count; ++i) {
        const GraphVertex *v = &g->vertices[i];
        const GraphAdjNode *adj = g->adj_lists[i];
        printf("  [%2d] %-8s (%-25s) %-7s : ",
               i, v->id, v->name, v->visible ? "VISIBLE" : "HIDDEN");
        if (!adj) {
            printf("NULL\n");
            continue;
        }
        while (adj != NULL) {
            printf("[v%d:%s '%s'] -> ",
                   adj->dest_vertex,
                   g->vertices[adj->dest_vertex].id,
                   adj->label);
            adj = adj->next;
        }
        printf("NULL\n");
    }
}

static void print_bfs_result(const Graph *g, const BFSResult *res) {
    int i;
    printf("\nBFS Status: %s\n", bfs_status_string(res->status));

    if (res->status == BFS_ERR_INVALID_VERTEX || res->status == BFS_ERR_HIDDEN_VERTEX) {
        printf("Cannot traverse: vertex must exist and be visible on the board.\n");
        return;
    }

    printf("Visit order (dequeue order): ");
    for (i = 0; i < res->visit_count; ++i) {
        printf("%s%s", (i > 0 ? " -> " : ""), g->vertices[res->visit_order[i]].id);
    }
    printf("\n");

    if (res->found) {
        printf("Shortest path (%d vertices, %d edges): ",
               res->path_length, res->edge_count);
        for (i = 0; i < res->path_length; ++i) {
            int v = res->path_vertices[i];
            if (i > 0) {
                printf(" --(%s)--> ", res->path_edge_labels[i - 1]);
            }
            printf("%s", g->vertices[v].id);
            if (g->vertices[v].type == GRAPH_VERTEX_SUSPECT) {
                printf("(%s)", g->vertices[v].name);
            }
        }
        printf("\n");
    } else {
        printf("No path connects %s and %s in the current graph.\n",
               g->vertices[res->source].id, g->vertices[res->destination].id);
    }

    printf("\nBFS Queue & Parent Trace (%d steps):\n", res->step_count);
    for (i = 0; i < res->step_count; ++i) {
        const BFSStep *st = &res->steps[i];
        int j;
        printf("  Step %2d | %-7s %-8s",
               i + 1,
               st->type == BFS_EVENT_ENQUEUE ? "ENQUEUE" : "DEQUEUE",
               g->vertices[st->vertex].id);
        if (st->type == BFS_EVENT_ENQUEUE && st->parent_vertex >= 0) {
            printf(" (parent=%s)", g->vertices[st->parent_vertex].id);
        } else {
            printf("           ");
        }
        printf(" | Q(f=%d,r=%d,sz=%d): [",
               st->queue_front, st->queue_rear, st->queue_size);
        for (j = 0; j < st->queue_size; ++j) {
            printf("%s%s", (j > 0 ? ", " : ""), g->vertices[st->queue_items[j]].id);
        }
        printf("]\n");
    }
}

static void bfs_shortest_path_flow(GameState *gs) {
    char src_id[32], dst_id[32];
    BFSResult res;
    int i;

    print_divider();
    printf("BFS SHORTEST PATH\n");
    print_divider();
    printf("Visible vertices: ");
    for (i = 0; i < gs->graph.vertex_count; ++i) {
        if (gs->graph.vertices[i].visible) {
            printf("%s(%s) ", gs->graph.vertices[i].id, gs->graph.vertices[i].name);
        }
    }
    printf("\n");

    if (!read_line("Source ID (e.g. C03, INCIDENT, S02): ", src_id, sizeof(src_id)) ||
        src_id[0] == '\0') {
        return;
    }
    if (!read_line("Destination ID (e.g. S02, C04): ", dst_id, sizeof(dst_id)) ||
        dst_id[0] == '\0') {
        return;
    }
    to_upper_inplace(src_id);
    to_upper_inplace(dst_id);

    game_find_shortest_path(gs, src_id, dst_id, &res);
    print_bfs_result(&gs->graph, &res);
}

static void print_dfs_trace(const Graph *g, const DFSTrace *tr) {
    int i;
    printf("Visit order: ");
    for (i = 0; i < tr->visit_count; ++i) {
        printf("%s%s", (i > 0 ? " -> " : ""), g->vertices[tr->visit_order[i]].id);
    }
    printf("\nMax recursion depth: %d\n", tr->max_depth);

    printf("Recursion & Backtracking Trace (%d events):\n", tr->event_count);
    for (i = 0; i < tr->event_count; ++i) {
        const DFSEvent *ev = &tr->events[i];
        int d;
        printf("  ");
        for (d = 0; d < ev->depth; ++d) {
            printf("  ");
        }
        printf("[comp %d | depth %d] %-10s %s",
               ev->component_id + 1, ev->depth,
               dfs_event_type_name(ev->type),
               g->vertices[ev->vertex].id);
        if (ev->parent_vertex >= 0) {
            printf(" (from %s)", g->vertices[ev->parent_vertex].id);
        }
        printf("\n");
    }
}

static void dfs_traversal_flow(GameState *gs) {
    char start_id[32];
    DFSTrace tr;
    DFSStatus st;
    int i;

    print_divider();
    printf("DFS EXPLORATION FROM VERTEX\n");
    print_divider();
    printf("Visible vertices: ");
    for (i = 0; i < gs->graph.vertex_count; ++i) {
        if (gs->graph.vertices[i].visible) {
            printf("%s ", gs->graph.vertices[i].id);
        }
    }
    printf("\n");

    if (!read_line("Start vertex ID (e.g. INCIDENT, C03, C08): ", start_id, sizeof(start_id)) ||
        start_id[0] == '\0') {
        return;
    }
    to_upper_inplace(start_id);

    st = game_dfs_from(gs, start_id, &tr);
    if (st != DFS_OK) {
        printf("DFS cannot start: vertex '%s' is invalid or hidden.\n", start_id);
        return;
    }
    print_dfs_trace(&gs->graph, &tr);
    printf("\nNote: Graph reachability shows associations, not proof of guilt.\n");
}

static void dfs_components_flow(GameState *gs) {
    DFSComponentsResult res;
    int c_idx, j;

    print_divider();
    printf("DISCONNECTED EVIDENCE GROUPS (DFS Connected Components)\n");
    print_divider();

    if (!game_find_components(gs, &res)) {
        printf("Failed to compute connected components.\n");
        return;
    }

    printf("Total visible components: %d (isolated vertices: %d)\n",
           res.component_count, res.isolated_count);

    for (c_idx = 0; c_idx < res.component_count; ++c_idx) {
        const DFSComponent *comp = &res.components[c_idx];
        printf("  Group %d (size=%d%s): ",
               comp->component_id + 1,
               comp->size,
               comp->is_isolated ? ", ISOLATED" : "");
        for (j = 0; j < comp->size; ++j) {
            int v = comp->vertices[j];
            printf("%s%s(%s)",
                   (j > 0 ? ", " : ""),
                   gs->graph.vertices[v].id,
                   gs->graph.vertices[v].name);
        }
        printf("\n");
    }

    printf("\n");
    print_dfs_trace(&gs->graph, &res.trace);
}

static void print_queue_state(const CircularQueue *q) {
    int snap[MM_QUEUE_MAX_CAPACITY];
    int n = queue_snapshot(q, snap, MM_QUEUE_MAX_CAPACITY);
    int i;
    printf("  Queue state: front=%d, rear=%d, size=%d/%d | FIFO: [",
           q->front, q->rear, q->size, q->capacity);
    for (i = 0; i < n; ++i) {
        printf("%s%d", (i > 0 ? ", " : ""), snap[i]);
    }
    printf("]\n");
}

static void circular_queue_inspector_flow(void) {
    CircularQueue q;
    int choice = -1;

    queue_init(&q, 4);
    print_divider();
    printf("CIRCULAR QUEUE INSPECTOR (capacity=4)\n");
    print_divider();

    while (1) {
        print_queue_state(&q);
        printf("  1. Enqueue integer\n");
        printf("  2. Dequeue\n");
        printf("  3. Peek front\n");
        printf("  4. Run wraparound + overflow/underflow demo\n");
        printf("  5. Clear queue\n");
        printf("  0. Back\n");
        if (!read_int_in_range("Choose queue op: ", 0, 5, &choice) || choice == 0) {
            return;
        }
        if (choice == 1) {
            int val = 0;
            if (read_int_in_range("Integer value (-999..999): ", -999, 999, &val)) {
                QueueStatus st = queue_enqueue(&q, val);
                printf("  Enqueue %d -> %s\n", val, queue_status_string(st));
            }
        } else if (choice == 2) {
            int val = 0;
            QueueStatus st = queue_dequeue(&q, &val);
            if (st == QUEUE_OK) {
                printf("  Dequeued %d\n", val);
            } else {
                printf("  Dequeue failed: %s\n", queue_status_string(st));
            }
        } else if (choice == 3) {
            int val = 0;
            QueueStatus st = queue_peek(&q, &val);
            if (st == QUEUE_OK) {
                printf("  Front value: %d\n", val);
            } else {
                printf("  Peek failed: %s\n", queue_status_string(st));
            }
        } else if (choice == 4) {
            int out = 0;
            int step;
            queue_init(&q, 4);
            printf("\nRunning wraparound demo (capacity=4):\n");
            for (step = 10; step <= 40; step += 10) {
                printf("  Enqueue %d -> %s | ", step, queue_status_string(queue_enqueue(&q, step)));
                print_queue_state(&q);
            }
            printf("  Enqueue 50 -> %s (expected overflow)\n",
                   queue_status_string(queue_enqueue(&q, 50)));
            queue_dequeue(&q, &out);
            printf("  Dequeue -> %d | ", out);
            print_queue_state(&q);
            queue_dequeue(&q, &out);
            printf("  Dequeue -> %d | ", out);
            print_queue_state(&q);
            printf("  Enqueue 50 (wraps rear to 0!) -> %s | ",
                   queue_status_string(queue_enqueue(&q, 50)));
            print_queue_state(&q);
            printf("  Enqueue 60 (wraps rear to 1!) -> %s | ",
                   queue_status_string(queue_enqueue(&q, 60)));
            print_queue_state(&q);
        } else if (choice == 5) {
            queue_clear(&q);
            printf("  Queue cleared.\n");
        }
    }
}

static void inspect_hash_table_flow(GameState *gs) {
    size_t i;
    char probe_key[32];
    int kind = 0, idx = -1;
    HashProbeTrace trace;

    print_divider();
    printf("HASH TABLE (Double Hashing, dynamic prime capacity=%lu, count=%lu)\n",
           (unsigned long)gs->id_table.capacity,
           (unsigned long)gs->id_table.count);
    print_divider();
    for (i = 0; i < gs->id_table.capacity; ++i) {
        const HashSlot *slot = &gs->id_table.slots[i];
        if (slot->state == SLOT_OCCUPIED) {
            printf("  [%2lu] %-18s -> %-13s (index %d)\n",
                   (unsigned long)i, slot->key,
                   hash_kind_name(slot->kind), slot->index);
        } else if (slot->state == SLOT_DELETED) {
            printf("  [%2lu] <DELETED>\n", (unsigned long)i);
        }
    }
    printf("  (Empty slots omitted for readability; total slots = %lu)\n",
           (unsigned long)gs->id_table.capacity);
    if (gs->has_last_hash_trace) {
        printf("\nLast automatic lookup trace:\n");
        print_hash_trace(&gs->last_hash_trace);
    }
    if (read_line("\nEnter an ID to trace lookup (e.g. C05, S02, K01, X99) or Enter to skip: ",
                  probe_key, sizeof(probe_key)) && probe_key[0] != '\0') {
        to_upper_inplace(probe_key);
        if (game_lookup_id(gs, probe_key, &kind, &idx, &trace)) {
            printf("Lookup succeeded: %s -> %s[%d]\n",
                   probe_key, hash_kind_name(kind), idx);
        } else {
            printf("Lookup unsuccessful: '%s' not in table.\n", probe_key);
        }
        print_hash_trace(&trace);
    }
}

static void inspect_stack_and_tree_flow(GameState *gs) {
    char tree_buf[1024];
    ExprEvalTrace et;
    int s_idx;

    print_divider();
    printf("HISTORY STACK & BINARY EXPRESSION TREE\n");
    print_divider();
    printf("History Stack (top=%d, size=%d, capacity=%d):\n",
           gs->history_stack.top,
           stack_size(&gs->history_stack),
           gs->history_stack.capacity);
    if (stack_is_empty(&gs->history_stack)) {
        printf("  (stack is empty)\n");
    } else {
        for (s_idx = gs->history_stack.top; s_idx >= 0; --s_idx) {
            const HistoryEntry *e = &gs->history_stack.items[s_idx];
            printf("  [%d]%s Link %s: %s + %s (%s)\n",
                   s_idx,
                   (s_idx == gs->history_stack.top) ? " <-- TOP" : "        ",
                   e->link_id, e->evidence_a_id, e->evidence_b_id, e->relation);
        }
    }

    printf("\nPostfix proof rule: %s\n", gs->case_data->postfix_proof_expr);
    printf("Binary Expression Tree (%d nodes):\n", expr_count_nodes(gs->proof_tree));
    expr_format_tree(gs->proof_tree, tree_buf, sizeof(tree_buf));
    printf("%s", tree_buf);
    game_is_proof_satisfied_now(gs, &et);
    print_eval_trace(&et);
}

static void inspect_candidate_intersection_flow(const GameState *gs) {
    const Case *c = gs->case_data;
    int i;
    print_divider();
    printf("CANDIDATE SET INTERSECTION BREAKDOWN\n");
    print_divider();
    printf("Starting set: all %d suspects\n", c->suspect_count);
    for (i = 0; i < c->link_rule_count; ++i) {
        const LinkRule *r = &c->link_rules[i];
        if (gs->link_accepted[i]) {
            int j;
            printf("  Active [%s] (%s): ", r->id,
                   r->constrains_suspects ? "intersects" : "no filter");
            for (j = 0; j < c->suspect_count; ++j) {
                if (suspect_set_contains(&r->matching_suspects, j)) {
                    printf("%s ", c->suspects[j].name);
                }
            }
            printf("\n");
        }
    }
    print_candidate_names(c, &gs->current_candidates);
}

static void dsa_lab_submenu(GameState *gs) {
    int choice = -1;
    while (1) {
        print_divider();
        printf("DSA LAB & GRAPH TOOLS\n");
        print_divider();
        printf("  1. Display adjacency lists (Graph)\n");
        printf("  2. Find shortest evidence connection (BFS)\n");
        printf("  3. Explore connections from vertex (DFS)\n");
        printf("  4. Identify disconnected evidence groups (DFS Components)\n");
        printf("  5. Inspect circular queue operations\n");
        printf("  6. Inspect hash table & probe ID\n");
        printf("  7. Inspect history stack & binary expression tree\n");
        printf("  8. Inspect candidate set intersection\n");
        printf("  9. View live investigation statistics\n");
        printf("  0. Back to main menu\n");
        if (!read_int_in_range("Choose DSA tool: ", 0, 9, &choice) || choice == 0) {
            return;
        }
        switch (choice) {
            case 1: show_adjacency_lists(gs); break;
            case 2: bfs_shortest_path_flow(gs); break;
            case 3: dfs_traversal_flow(gs); break;
            case 4: dfs_components_flow(gs); break;
            case 5: circular_queue_inspector_flow(); break;
            case 6: inspect_hash_table_flow(gs); break;
            case 7: inspect_stack_and_tree_flow(gs); break;
            case 8: inspect_candidate_intersection_flow(gs); break;
            case 9: print_investigation_report(gs); break;
            default: break;
        }
    }
}

static void accuse_flow(GameState *gs) {
    const Case *c = gs->case_data;
    int i;
    int pick_suspect, pick_method;
    char cite_buf[128];
    const char *cited_ids[MM_MAX_LINKS];
    int cited_count = 0;
    int accepted_indices[MM_MAX_LINKS];
    int accepted_count = 0;
    VerdictResult verdict;

    print_divider();
    printf("MAKE FINAL ACCUSATION\n");
    print_divider();

    if (gs->solved) {
        printf("This case is already solved.\n");
        print_investigation_report(gs);
        return;
    }

    printf("Suspects:\n");
    for (i = 0; i < c->suspect_count; ++i) {
        printf("  %d. [%s] %s (%s)\n",
               i + 1, c->suspects[i].id, c->suspects[i].name, c->suspects[i].role);
    }
    printf("  0. Cancel\n");
    if (!read_int_in_range("Choose suspect number: ", 0, c->suspect_count, &pick_suspect) ||
        pick_suspect == 0) {
        return;
    }

    printf("\nMethods:\n");
    for (i = 0; i < c->method_count; ++i) {
        printf("  %d. [%s] %s - %s\n",
               i + 1, c->methods[i].id, c->methods[i].name, c->methods[i].description);
    }
    printf("  0. Cancel\n");
    if (!read_int_in_range("Choose method number: ", 0, c->method_count, &pick_method) ||
        pick_method == 0) {
        return;
    }

    printf("\nAccepted connections on your board:\n");
    for (i = 0; i < c->link_rule_count; ++i) {
        if (gs->link_accepted[i]) {
            accepted_indices[accepted_count++] = i;
            printf("  [%s] %s + %s (%s)\n",
                   c->link_rules[i].id,
                   c->link_rules[i].evidence_a_id,
                   c->link_rules[i].evidence_b_id,
                   c->link_rules[i].relation_label);
        }
    }
    if (accepted_count == 0) {
        printf("  (none yet)\n");
    }

    printf("Enter link IDs to cite (e.g. 'A B C', 'all', or 'none'): ");
    if (!read_line(NULL, cite_buf, sizeof(cite_buf))) {
        return;
    }

    to_upper_inplace(cite_buf);
    if (strcmp(cite_buf, "ALL") == 0) {
        for (i = 0; i < accepted_count; ++i) {
            cited_ids[cited_count++] = c->link_rules[accepted_indices[i]].id;
        }
    } else if (strcmp(cite_buf, "NONE") != 0 && cite_buf[0] != '\0') {
        char *tok = strtok(cite_buf, " ,;\t");
        while (tok != NULL && cited_count < MM_MAX_LINKS) {
            cited_ids[cited_count++] = tok;
            tok = strtok(NULL, " ,;\t");
        }
    }

    game_accuse(gs,
                c->suspects[pick_suspect - 1].id,
                c->methods[pick_method - 1].id,
                cited_ids,
                cited_count,
                &verdict);

    printf("\nVerdict [%s]: %s\n", verdict_status_string(verdict.status), verdict.message);
    if (game_shows_dsa_details(gs)) {
        print_eval_trace(&verdict.eval_trace);
        print_candidate_names(c, &verdict.remaining_candidates);
    }

    if (verdict.status == VERDICT_SOLVED) {
        print_divider();
        if (verdict.epilogue_evidence_index >= 0) {
            const Evidence *ep = &c->evidence[verdict.epilogue_evidence_index];
            printf("EPILOGUE UNLOCKED: [%s] %s\n", ep->id, ep->title);
            printf("%s\n\n", ep->text);
        }
        if (verdict.walkthrough) {
            printf("%s\n", verdict.walkthrough);
        }
        print_investigation_report(gs);
    }
}

static void whatif_analysis_flow(GameState *gs) {
    char msg[256];
    int choice = -1;

    if (!game_enter_whatif(gs, msg, sizeof(msg))) {
        printf("\n%s\n", msg);
        return;
    }
    printf("\n%s\n", msg);

    while (1) {
        const Case *c = gs->case_data;
        int i;
        ExprEvalTrace et;
        bool satisfied = game_is_proof_satisfied_now(gs, &et);

        print_divider();
        printf("WHAT-IF ANALYSIS MODE (Solved Record Preserved)\n");
        print_divider();
        printf("Links status:\n");
        for (i = 0; i < c->link_rule_count; ++i) {
            const LinkRule *r = &c->link_rules[i];
            printf("  [%s] %-7s | %s + %s (%s)\n",
                   r->id,
                   gs->link_accepted[i] ? "ACTIVE" : "REMOVED",
                   r->evidence_a_id, r->evidence_b_id, r->relation_label);
        }
        print_candidate_names(c, &gs->current_candidates);
        printf("Proof (%s): %s\n",
               c->postfix_proof_expr,
               satisfied ? "COMPLETE (TRUE)" : "INCOMPLETE (FALSE)");
        print_eval_trace(&et);

        printf("\n  1. Temporarily remove an active link\n");
        printf("  2. Restore or enable a link\n");
        printf("  3. View graph & adjacency lists\n");
        printf("  4. Run BFS shortest path\n");
        printf("  5. Run DFS connected components\n");
        printf("  0. Exit What-if Analysis (restore solved state)\n");

        if (!read_int_in_range("What-if option: ", 0, 5, &choice)) {
            if (feof(stdin)) {
                break;
            }
            continue;
        }
        if (choice == 0) {
            break;
        } else if (choice == 1) {
            char link_id[16];
            WhatIfLinkResult res;
            if (read_line("Link ID to remove (e.g. C): ", link_id, sizeof(link_id))) {
                to_upper_inplace(link_id);
                game_whatif_remove_link(gs, link_id, &res);
                printf("  %s\n", res.message);
            }
        } else if (choice == 2) {
            char link_id[16];
            WhatIfLinkResult res;
            if (read_line("Link ID to restore/enable (e.g. C or D): ", link_id, sizeof(link_id))) {
                to_upper_inplace(link_id);
                game_whatif_restore_link(gs, link_id, &res);
                printf("  %s\n", res.message);
            }
        } else if (choice == 3) {
            show_adjacency_lists(gs);
        } else if (choice == 4) {
            bfs_shortest_path_flow(gs);
        } else if (choice == 5) {
            dfs_components_flow(gs);
        }
    }

    game_exit_whatif(gs, msg, sizeof(msg));
    printf("\n%s\n", msg);
}

static void print_menu(const GameState *gs) {
    bool dsa = game_shows_dsa_details(gs);
    printf("\n");
    print_divider();
    printf("MYSTERYMESH | %s | Mode: %s%s\n",
           gs->case_data->title,
           dsa ? "DSA LAB" : "PLAYER",
           gs->solved ? " [SOLVED]" : "");
    if (dsa) {
        printf("Discovered: %d/%d | Connections: %d | Contradictions: %d/%d | Suspects: %d/%d\n",
               gs->stats.evidence_discovered,
               gs->stats.playable_evidence_total,
               game_count_accepted_links(gs),
               gs->stats.contradictions_identified,
               gs->stats.total_contradictions,
               gs->current_candidates.count,
               gs->case_data->suspect_count);
    } else {
        printf("Evidence: %d/%d | Connections: %d | Interviewed: %d/%d | Contradictions: %d/%d | Hypotheses: %d\n",
               gs->stats.evidence_discovered,
               gs->stats.playable_evidence_total,
               game_count_accepted_links(gs),
               gs->stats.suspects_interviewed,
               gs->stats.total_suspects,
               gs->stats.contradictions_identified,
               gs->stats.total_contradictions,
               hypothesis_count(&gs->hypotheses));
    }
    print_divider();
    printf("  1. Case briefing & suspects\n");
    printf("  2. Locations & evidence\n");
    printf("  3. Interrogation & contradictions\n");
    printf("  4. Evidence board & hypotheses\n");
    printf("  5. View investigation graph\n");
    printf("  6. Make final accusation\n");
    printf("  7. Enter What-if Analysis%s\n",
           gs->solved ? "" : " (unlocks after solving)");
    printf("  8. Switch to %s\n", dsa ? "Player Mode" : "DSA Lab Mode");
    printf("  9. Reset investigation\n");
    printf(" 10. Exit\n");
    if (dsa) {
        printf(" 11. DSA Lab & graph tools\n");
    }
}

int main(void) {
    GameState gs;
    char err_buf[256];
    const Case *chime = case_get_thirteenth_chime();

    if (!game_init(&gs, chime, err_buf, sizeof(err_buf))) {
        fprintf(stderr, "Failed to initialize MysteryMesh: %s\n", err_buf);
        return 1;
    }

    printf("========================================================================\n");
    printf("  MysteryMesh -- Interactive DSA Mystery Solver (Milestone 3.5)\n");
    printf("========================================================================\n");
    show_briefing(&gs);

    while (1) {
        int choice = 0;
        int max_opt = game_shows_dsa_details(&gs) ? 11 : 10;
        print_menu(&gs);
        if (!read_int_in_range("Choose an option: ", 1, max_opt, &choice)) {
            if (feof(stdin)) {
                printf("\nEnd of input. Exiting.\n");
                break;
            }
            printf("Invalid choice. Please enter a number from 1 to %d.\n", max_opt);
            continue;
        }

        switch (choice) {
            case 1: case_and_suspects_submenu(&gs); break;
            case 2: locations_and_evidence_submenu(&gs); break;
            case 3: interrogation_submenu(&gs); break;
            case 4: evidence_board_submenu(&gs); break;
            case 5: show_investigation_graph(&gs); break;
            case 6: accuse_flow(&gs); break;
            case 7: whatif_analysis_flow(&gs); break;
            case 8:
                game_set_mode(&gs,
                              game_get_mode(&gs) == GAME_MODE_PLAYER
                                  ? GAME_MODE_DSA_LAB
                                  : GAME_MODE_PLAYER);
                printf("\nSwitched to %s Mode (investigation progress preserved).\n",
                       game_shows_dsa_details(&gs) ? "DSA LAB" : "PLAYER");
                break;
            case 9:
                game_reset(&gs);
                printf("\nInvestigation reset to initial state.\n");
                break;
            case 10:
                printf("\nExiting MysteryMesh. Goodbye!\n");
                game_free(&gs);
                return 0;
            case 11:
                dsa_lab_submenu(&gs);
                break;
            default:
                break;
        }
    }

    game_free(&gs);
    return 0;
}
