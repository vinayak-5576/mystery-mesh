#include "case_loader.h"

#include "../../vendor/cjson/cJSON.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct CaseStringPool {
    char **items;
    int count;
    int capacity;
};

static void set_err(char *err_buf, size_t err_cap, const char *msg) {
    if (err_buf && err_cap > 0) {
        snprintf(err_buf, err_cap, "%s", msg ? msg : "");
    }
}

static char *pool_strdup(CaseStringPool *pool, const char *src,
                         char *err_buf, size_t err_cap) {
    size_t len;
    char *copy;

    if (!pool || !src) {
        return NULL;
    }
    if (pool->count >= pool->capacity) {
        int new_cap = (pool->capacity == 0) ? 64 : (pool->capacity * 2);
        char **grown = (char **)realloc(pool->items, (size_t)new_cap * sizeof(char *));
        if (!grown) {
            set_err(err_buf, err_cap, "Out of memory growing case string pool.");
            return NULL;
        }
        pool->items = grown;
        pool->capacity = new_cap;
    }

    len = strlen(src);
    copy = (char *)malloc(len + 1u);
    if (!copy) {
        set_err(err_buf, err_cap, "Out of memory duplicating case string.");
        return NULL;
    }
    memcpy(copy, src, len + 1u);
    pool->items[pool->count++] = copy;
    return copy;
}

void case_free(Case *c) {
    int i;
    if (!c || !c->owned_pool) {
        return;
    }
    for (i = 0; i < c->owned_pool->count; ++i) {
        free(c->owned_pool->items[i]);
    }
    free(c->owned_pool->items);
    free(c->owned_pool);
    free(c);
}

static bool json_req_str(const cJSON *obj, const char *key, CaseStringPool *pool,
                         const char **out_str, char *err_buf, size_t err_cap) {
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(obj, key);
    const char *dup;
    if (!item || !cJSON_IsString(item) || !item->valuestring || item->valuestring[0] == '\0') {
        char msg[160];
        snprintf(msg, sizeof(msg), "Missing or invalid required string '%s'.", key);
        set_err(err_buf, err_cap, msg);
        return false;
    }
    dup = pool_strdup(pool, item->valuestring, err_buf, err_cap);
    if (!dup) {
        return false;
    }
    *out_str = dup;
    return true;
}

static bool json_opt_str(const cJSON *obj, const char *key, CaseStringPool *pool,
                         const char **out_str, char *err_buf, size_t err_cap) {
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (!item || cJSON_IsNull(item)) {
        *out_str = NULL;
        return true;
    }
    if (!cJSON_IsString(item) || !item->valuestring) {
        char msg[160];
        snprintf(msg, sizeof(msg), "Optional field '%s' must be a string or null.", key);
        set_err(err_buf, err_cap, msg);
        return false;
    }
    *out_str = pool_strdup(pool, item->valuestring, err_buf, err_cap);
    return (*out_str != NULL);
}

static bool json_req_bool(const cJSON *obj, const char *key, bool *out_val,
                          char *err_buf, size_t err_cap) {
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (!item || !cJSON_IsBool(item)) {
        char msg[160];
        snprintf(msg, sizeof(msg), "Missing or invalid required boolean '%s'.", key);
        set_err(err_buf, err_cap, msg);
        return false;
    }
    *out_val = cJSON_IsTrue(item) ? true : false;
    return true;
}

static bool json_opt_bool(const cJSON *obj, const char *key, bool default_val,
                          bool *out_val, char *err_buf, size_t err_cap) {
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (!item || cJSON_IsNull(item)) {
        *out_val = default_val;
        return true;
    }
    if (!cJSON_IsBool(item)) {
        char msg[160];
        snprintf(msg, sizeof(msg), "Optional field '%s' must be boolean.", key);
        set_err(err_buf, err_cap, msg);
        return false;
    }
    *out_val = cJSON_IsTrue(item) ? true : false;
    return true;
}

static bool json_req_array(const cJSON *obj, const char *key, int max_items,
                           const cJSON **arr_out, int *count_out,
                           char *err_buf, size_t err_cap) {
    const cJSON *arr = cJSON_GetObjectItemCaseSensitive(obj, key);
    int n;
    if (!arr || !cJSON_IsArray(arr)) {
        char msg[160];
        snprintf(msg, sizeof(msg), "Missing or invalid required array '%s'.", key);
        set_err(err_buf, err_cap, msg);
        return false;
    }
    n = cJSON_GetArraySize(arr);
    if (n > max_items) {
        char msg[160];
        snprintf(msg, sizeof(msg), "Array '%s' exceeds maximum capacity (%d > %d).",
                 key, n, max_items);
        set_err(err_buf, err_cap, msg);
        return false;
    }
    *arr_out = arr;
    *count_out = n;
    return true;
}

static bool json_opt_array(const cJSON *obj, const char *key, int max_items,
                           const cJSON **arr_out, int *count_out,
                           char *err_buf, size_t err_cap) {
    const cJSON *arr = cJSON_GetObjectItemCaseSensitive(obj, key);
    int n;
    if (!arr || cJSON_IsNull(arr)) {
        *arr_out = NULL;
        *count_out = 0;
        return true;
    }
    if (!cJSON_IsArray(arr)) {
        char msg[160];
        snprintf(msg, sizeof(msg), "Field '%s' must be an array.", key);
        set_err(err_buf, err_cap, msg);
        return false;
    }
    n = cJSON_GetArraySize(arr);
    if (n > max_items) {
        char msg[160];
        snprintf(msg, sizeof(msg), "Array '%s' exceeds maximum capacity (%d > %d).",
                 key, n, max_items);
        set_err(err_buf, err_cap, msg);
        return false;
    }
    *arr_out = arr;
    *count_out = n;
    return true;
}

static int resolve_location_id(const Case *c, const char *loc_id) {
    int i;
    if (!c || !loc_id) {
        return -1;
    }
    for (i = 0; i < c->location_count; ++i) {
        if (c->locations[i].id && strcmp(c->locations[i].id, loc_id) == 0) {
            return i;
        }
    }
    return -1;
}

static int resolve_suspect_id(const Case *c, const char *susp_id) {
    int i;
    if (!c || !susp_id) {
        return -1;
    }
    for (i = 0; i < c->suspect_count; ++i) {
        if (c->suspects[i].id && strcmp(c->suspects[i].id, susp_id) == 0) {
            return i;
        }
    }
    return -1;
}

static bool parse_condition_type(const char *str, DialogueConditionType *out_type) {
    if (!str || strcmp(str, "none") == 0) {
        *out_type = DCOND_NONE;
        return true;
    }
    if (strcmp(str, "evidence_discovered") == 0) {
        *out_type = DCOND_EVIDENCE_DISCOVERED;
        return true;
    }
    if (strcmp(str, "node_visited") == 0) {
        *out_type = DCOND_NODE_VISITED;
        return true;
    }
    if (strcmp(str, "contradiction_found") == 0) {
        *out_type = DCOND_CONTRADICTION_FOUND;
        return true;
    }
    if (strcmp(str, "link_accepted") == 0) {
        *out_type = DCOND_LINK_ACCEPTED;
        return true;
    }
    return false;
}

bool case_load_from_json_string(const char *json_text, Case **out_case,
                                 char *err_buf, size_t err_cap) {
    cJSON *root = NULL;
    Case *c = NULL;
    CaseStringPool *pool = NULL;
    const cJSON *arr = NULL;
    int i;

    if (!out_case) {
        set_err(err_buf, err_cap, "Output Case pointer is NULL.");
        return false;
    }
    *out_case = NULL;

    if (!json_text || json_text[0] == '\0') {
        set_err(err_buf, err_cap, "Empty JSON case input.");
        return false;
    }

    root = cJSON_Parse(json_text);
    if (!root || !cJSON_IsObject(root)) {
        cJSON_Delete(root);
        set_err(err_buf, err_cap, "Invalid JSON syntax or non-object root.");
        return false;
    }

    c = (Case *)calloc(1, sizeof(Case));
    pool = (CaseStringPool *)calloc(1, sizeof(CaseStringPool));
    if (!c || !pool) {
        free(c);
        free(pool);
        cJSON_Delete(root);
        set_err(err_buf, err_cap, "Out of memory allocating Case.");
        return false;
    }
    c->owned_pool = pool;

    /* Top-level metadata */
    if (!json_req_str(root, "id", pool, &c->id, err_buf, err_cap) ||
        !json_req_str(root, "title", pool, &c->title, err_buf, err_cap) ||
        !json_opt_str(root, "incident_label", pool, &c->incident_label, err_buf, err_cap) ||
        !json_opt_str(root, "difficulty", pool, &c->difficulty, err_buf, err_cap) ||
        !json_opt_str(root, "estimated_duration", pool, &c->estimated_duration, err_buf, err_cap) ||
        !json_req_str(root, "briefing", pool, &c->briefing, err_buf, err_cap) ||
        !json_req_str(root, "rules_text", pool, &c->rules_text, err_buf, err_cap) ||
        !json_req_str(root, "glossary_text", pool, &c->glossary_text, err_buf, err_cap) ||
        !json_req_str(root, "postfix_proof_expr", pool, &c->postfix_proof_expr, err_buf, err_cap) ||
        !json_opt_str(root, "epilogue_evidence_id", pool, &c->epilogue_evidence_id, err_buf, err_cap) ||
        !json_opt_str(root, "solved_walkthrough", pool, &c->solved_walkthrough, err_buf, err_cap)) {
        goto fail;
    }

    /* Locations */
    if (!json_req_array(root, "locations", MM_MAX_LOCATIONS, &arr, &c->location_count, err_buf, err_cap)) {
        goto fail;
    }
    for (i = 0; i < c->location_count; ++i) {
        const cJSON *item = cJSON_GetArrayItem(arr, i);
        if (!cJSON_IsObject(item) ||
            !json_req_str(item, "id", pool, &c->locations[i].id, err_buf, err_cap) ||
            !json_req_str(item, "name", pool, &c->locations[i].name, err_buf, err_cap) ||
            !json_req_str(item, "description", pool, &c->locations[i].description, err_buf, err_cap)) {
            goto fail;
        }
    }

    /* Location Actions (optional) */
    if (!json_opt_array(root, "location_actions", MM_MAX_LOCATION_ACTIONS,
                        &arr, &c->location_action_count, err_buf, err_cap)) {
        goto fail;
    }
    for (i = 0; i < c->location_action_count; ++i) {
        const cJSON *item = cJSON_GetArrayItem(arr, i);
        const char *loc_id = NULL;
        int loc_idx;
        if (!cJSON_IsObject(item) ||
            !json_req_str(item, "id", pool, &c->location_actions[i].id, err_buf, err_cap) ||
            !json_req_str(item, "location_id", pool, &loc_id, err_buf, err_cap) ||
            !json_req_str(item, "label", pool, &c->location_actions[i].label, err_buf, err_cap) ||
            !json_req_str(item, "result_text", pool, &c->location_actions[i].result_text, err_buf, err_cap)) {
            goto fail;
        }
        loc_idx = resolve_location_id(c, loc_id);
        if (loc_idx < 0) {
            set_err(err_buf, err_cap, "Location action references unknown location_id.");
            goto fail;
        }
        c->location_actions[i].location_index = loc_idx;
    }

    /* Suspects */
    if (!json_req_array(root, "suspects", MM_MAX_SUSPECTS, &arr, &c->suspect_count, err_buf, err_cap)) {
        goto fail;
    }
    for (i = 0; i < c->suspect_count; ++i) {
        const cJSON *item = cJSON_GetArrayItem(arr, i);
        if (!cJSON_IsObject(item) ||
            !json_req_str(item, "id", pool, &c->suspects[i].id, err_buf, err_cap) ||
            !json_req_str(item, "name", pool, &c->suspects[i].name, err_buf, err_cap) ||
            !json_req_str(item, "role", pool, &c->suspects[i].role, err_buf, err_cap) ||
            !json_req_str(item, "statement", pool, &c->suspects[i].statement, err_buf, err_cap) ||
            !json_opt_str(item, "background", pool, &c->suspects[i].background, err_buf, err_cap) ||
            !json_opt_str(item, "alibi_summary", pool, &c->suspects[i].alibi_summary, err_buf, err_cap) ||
            !json_opt_str(item, "dialogue_root_id", pool, &c->suspects[i].dialogue_root_id, err_buf, err_cap)) {
            goto fail;
        }
    }

    /* Evidence */
    if (!json_req_array(root, "evidence", MM_MAX_EVIDENCE, &arr, &c->evidence_count, err_buf, err_cap)) {
        goto fail;
    }
    for (i = 0; i < c->evidence_count; ++i) {
        const cJSON *item = cJSON_GetArrayItem(arr, i);
        const char *loc_id = NULL;
        int loc_idx;
        if (!cJSON_IsObject(item) ||
            !json_req_str(item, "id", pool, &c->evidence[i].id, err_buf, err_cap) ||
            !json_req_str(item, "location_id", pool, &loc_id, err_buf, err_cap) ||
            !json_req_str(item, "title", pool, &c->evidence[i].title, err_buf, err_cap) ||
            !json_req_str(item, "text", pool, &c->evidence[i].text, err_buf, err_cap) ||
            !json_opt_bool(item, "is_epilogue", false, &c->evidence[i].is_epilogue, err_buf, err_cap) ||
            !json_opt_bool(item, "requires_unlock", false, &c->evidence[i].requires_unlock, err_buf, err_cap) ||
            !json_opt_str(item, "unlock_action_id", pool, &c->evidence[i].unlock_action_id, err_buf, err_cap) ||
            !json_opt_str(item, "locked_hint", pool, &c->evidence[i].locked_hint, err_buf, err_cap)) {
            goto fail;
        }
        loc_idx = resolve_location_id(c, loc_id);
        if (loc_idx < 0) {
            set_err(err_buf, err_cap, "Evidence references unknown location_id.");
            goto fail;
        }
        c->evidence[i].location_index = loc_idx;
    }

    /* Relation labels */
    if (!json_req_array(root, "relation_labels", MM_MAX_RELATIONS,
                        &arr, &c->relation_count, err_buf, err_cap)) {
        goto fail;
    }
    for (i = 0; i < c->relation_count; ++i) {
        const cJSON *item = cJSON_GetArrayItem(arr, i);
        if (!cJSON_IsString(item) || !item->valuestring || item->valuestring[0] == '\0') {
            set_err(err_buf, err_cap, "Relation label must be a non-empty string.");
            goto fail;
        }
        c->relation_labels[i] = pool_strdup(pool, item->valuestring, err_buf, err_cap);
        if (!c->relation_labels[i]) {
            goto fail;
        }
    }

    /* Link Rules */
    if (!json_req_array(root, "link_rules", MM_MAX_LINKS,
                        &arr, &c->link_rule_count, err_buf, err_cap)) {
        goto fail;
    }
    for (i = 0; i < c->link_rule_count; ++i) {
        const cJSON *item = cJSON_GetArrayItem(arr, i);
        const cJSON *susp_arr = NULL;
        int j, susp_n;
        LinkRule *r = &c->link_rules[i];

        if (!cJSON_IsObject(item) ||
            !json_req_str(item, "id", pool, &r->id, err_buf, err_cap) ||
            !json_req_str(item, "evidence_a_id", pool, &r->evidence_a_id, err_buf, err_cap) ||
            !json_req_str(item, "evidence_b_id", pool, &r->evidence_b_id, err_buf, err_cap) ||
            !json_req_str(item, "relation_label", pool, &r->relation_label, err_buf, err_cap) ||
            !json_req_bool(item, "constrains_suspects", &r->constrains_suspects, err_buf, err_cap) ||
            !json_opt_bool(item, "connect_incident_to_a", r->constrains_suspects,
                           &r->connect_incident_to_a, err_buf, err_cap) ||
            !json_opt_str(item, "category", pool, &r->category, err_buf, err_cap) ||
            !json_req_str(item, "consequence", pool, &r->consequence, err_buf, err_cap) ||
            !json_opt_str(item, "missing_hint", pool, &r->missing_hint, err_buf, err_cap)) {
            goto fail;
        }

        suspect_set_init_empty(&r->matching_suspects, c->suspect_count);
        susp_arr = cJSON_GetObjectItemCaseSensitive(item, "matching_suspect_ids");
        if (!susp_arr || !cJSON_IsArray(susp_arr)) {
            set_err(err_buf, err_cap, "Link rule missing 'matching_suspect_ids' array.");
            goto fail;
        }
        susp_n = cJSON_GetArraySize(susp_arr);
        for (j = 0; j < susp_n; ++j) {
            const cJSON *sid = cJSON_GetArrayItem(susp_arr, j);
            int s_idx;
            if (!cJSON_IsString(sid) || !sid->valuestring) {
                set_err(err_buf, err_cap, "matching_suspect_ids entries must be strings.");
                goto fail;
            }
            s_idx = resolve_suspect_id(c, sid->valuestring);
            if (s_idx < 0) {
                set_err(err_buf, err_cap, "Link rule references unknown suspect ID.");
                goto fail;
            }
            suspect_set_add(&r->matching_suspects, s_idx);
        }
    }

    /* Methods */
    if (!json_req_array(root, "methods", MM_MAX_METHODS, &arr, &c->method_count, err_buf, err_cap)) {
        goto fail;
    }
    for (i = 0; i < c->method_count; ++i) {
        const cJSON *item = cJSON_GetArrayItem(arr, i);
        if (!cJSON_IsObject(item) ||
            !json_req_str(item, "id", pool, &c->methods[i].id, err_buf, err_cap) ||
            !json_req_str(item, "name", pool, &c->methods[i].name, err_buf, err_cap) ||
            !json_req_str(item, "description", pool, &c->methods[i].description, err_buf, err_cap) ||
            !json_req_bool(item, "is_correct", &c->methods[i].is_correct, err_buf, err_cap)) {
            goto fail;
        }
    }

    /* Pair hints (optional) */
    if (!json_opt_array(root, "pair_hints", MM_MAX_PAIR_HINTS,
                        &arr, &c->pair_hint_count, err_buf, err_cap)) {
        goto fail;
    }
    for (i = 0; i < c->pair_hint_count; ++i) {
        const cJSON *item = cJSON_GetArrayItem(arr, i);
        if (!cJSON_IsObject(item) ||
            !json_req_str(item, "evidence_a_id", pool, &c->pair_hints[i].evidence_a_id, err_buf, err_cap) ||
            !json_req_str(item, "evidence_b_id", pool, &c->pair_hints[i].evidence_b_id, err_buf, err_cap) ||
            !json_opt_str(item, "relation_label", pool, &c->pair_hints[i].relation_label, err_buf, err_cap) ||
            !json_req_str(item, "hint", pool, &c->pair_hints[i].hint, err_buf, err_cap)) {
            goto fail;
        }
    }

    /* Dialogue nodes (optional) */
    if (!json_opt_array(root, "dialogue_nodes", MM_MAX_DIALOGUE_NODES,
                        &arr, &c->dialogue_node_count, err_buf, err_cap)) {
        goto fail;
    }
    for (i = 0; i < c->dialogue_node_count; ++i) {
        const cJSON *item = cJSON_GetArrayItem(arr, i);
        const cJSON *ch_arr = NULL;
        int j;
        DialogueNode *dn = &c->dialogue_nodes[i];

        if (!cJSON_IsObject(item) ||
            !json_req_str(item, "id", pool, &dn->id, err_buf, err_cap) ||
            !json_req_str(item, "suspect_id", pool, &dn->suspect_id, err_buf, err_cap) ||
            !json_req_str(item, "speaker_line", pool, &dn->speaker_line, err_buf, err_cap) ||
            !json_opt_str(item, "finding_note", pool, &dn->finding_note, err_buf, err_cap) ||
            !json_opt_bool(item, "is_confrontation_node", false,
                           &dn->is_confrontation_node, err_buf, err_cap)) {
            goto fail;
        }

        if (!json_opt_array(item, "choices", MM_MAX_DIALOGUE_CHOICES,
                            &ch_arr, &dn->choice_count, err_buf, err_cap)) {
            goto fail;
        }
        for (j = 0; j < dn->choice_count; ++j) {
            const cJSON *ch_obj = cJSON_GetArrayItem(ch_arr, j);
            const char *cond_str = NULL;
            DialogueChoice *ch = &dn->choices[j];
            if (!cJSON_IsObject(ch_obj) ||
                !json_req_str(ch_obj, "label", pool, &ch->label, err_buf, err_cap) ||
                !json_req_str(ch_obj, "next_node_id", pool, &ch->next_node_id, err_buf, err_cap) ||
                !json_opt_str(ch_obj, "condition_type", pool, &cond_str, err_buf, err_cap) ||
                !json_opt_str(ch_obj, "condition_target_id", pool, &ch->condition_target_id, err_buf, err_cap) ||
                !json_opt_str(ch_obj, "locked_hint", pool, &ch->locked_hint, err_buf, err_cap)) {
                goto fail;
            }
            if (!parse_condition_type(cond_str, &ch->condition_type)) {
                set_err(err_buf, err_cap, "Unknown dialogue condition_type in JSON.");
                goto fail;
            }
        }
    }

    /* Contradictions (optional) */
    if (!json_opt_array(root, "contradictions", MM_MAX_CONTRADICTIONS,
                        &arr, &c->contradiction_count, err_buf, err_cap)) {
        goto fail;
    }
    for (i = 0; i < c->contradiction_count; ++i) {
        const cJSON *item = cJSON_GetArrayItem(arr, i);
        ContradictionRule *cr = &c->contradictions[i];
        if (!cJSON_IsObject(item) ||
            !json_req_str(item, "id", pool, &cr->id, err_buf, err_cap) ||
            !json_req_str(item, "suspect_id", pool, &cr->suspect_id, err_buf, err_cap) ||
            !json_req_str(item, "claim_node_id", pool, &cr->claim_node_id, err_buf, err_cap) ||
            !json_req_str(item, "claim_summary", pool, &cr->claim_summary, err_buf, err_cap) ||
            !json_req_str(item, "evidence_id", pool, &cr->evidence_id, err_buf, err_cap) ||
            !json_req_str(item, "unlock_node_id", pool, &cr->unlock_node_id, err_buf, err_cap) ||
            !json_req_str(item, "finding_text", pool, &cr->finding_text, err_buf, err_cap)) {
            goto fail;
        }
    }

    /* Case hints (optional) */
    if (!json_opt_array(root, "hints", MM_MAX_CASE_HINTS,
                        &arr, &c->hint_count, err_buf, err_cap)) {
        goto fail;
    }
    for (i = 0; i < c->hint_count; ++i) {
        const cJSON *item = cJSON_GetArrayItem(arr, i);
        if (!cJSON_IsObject(item) ||
            !json_opt_str(item, "required_link_id", pool, &c->hints[i].required_link_id, err_buf, err_cap) ||
            !json_req_str(item, "text", pool, &c->hints[i].text, err_buf, err_cap)) {
            goto fail;
        }
    }

    /* Run strict core validation before returning the Case. */
    if (!case_validate(c, err_buf, (int)err_cap)) {
        goto fail;
    }

    cJSON_Delete(root);
    *out_case = c;
    return true;

fail:
    cJSON_Delete(root);
    case_free(c);
    return false;
}

bool case_load_from_file(const char *filepath, Case **out_case,
                         char *err_buf, size_t err_cap) {
    FILE *fp;
    long fsize;
    char *buf;
    size_t nread;
    bool ok;

    if (!filepath || !out_case) {
        set_err(err_buf, err_cap, "Invalid file path or output pointer.");
        return false;
    }
    *out_case = NULL;

    fp = fopen(filepath, "rb");
    if (!fp) {
        char msg[256];
        snprintf(msg, sizeof(msg), "Cannot open case file '%s'.", filepath);
        set_err(err_buf, err_cap, msg);
        return false;
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        set_err(err_buf, err_cap, "Failed seeking case file.");
        return false;
    }
    fsize = ftell(fp);
    if (fsize <= 0 || fsize > 4L * 1024L * 1024L) {
        fclose(fp);
        set_err(err_buf, err_cap, "Case file is empty or exceeds 4 MB limit.");
        return false;
    }
    rewind(fp);

    buf = (char *)malloc((size_t)fsize + 1u);
    if (!buf) {
        fclose(fp);
        set_err(err_buf, err_cap, "Out of memory reading case file.");
        return false;
    }

    nread = fread(buf, 1u, (size_t)fsize, fp);
    fclose(fp);
    buf[nread] = '\0';

    ok = case_load_from_json_string(buf, out_case, err_buf, err_cap);
    free(buf);
    return ok;
}
