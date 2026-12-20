#include "hash.h"

#include <stdlib.h>
#include <string.h>

static void copy_key_safe(char *dst, size_t dst_cap, const char *src) {
    size_t i = 0;
    if (!dst || dst_cap == 0) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    while (i + 1 < dst_cap && src[i] != '\0') {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

bool hash_is_prime(size_t n) {
    size_t i;
    if (n < 2) {
        return false;
    }
    if (n == 2 || n == 3) {
        return true;
    }
    if (n % 2 == 0 || n % 3 == 0) {
        return false;
    }
    for (i = 5; i * i <= n; i += 6) {
        if (n % i == 0 || n % (i + 2) == 0) {
            return false;
        }
    }
    return true;
}

size_t hash_next_prime(size_t min_n) {
    size_t candidate = (min_n < 3u) ? 3u : min_n;
    if (candidate % 2u == 0u) {
        candidate++;
    }
    while (!hash_is_prime(candidate)) {
        candidate += 2u;
    }
    return candidate;
}

/* Primary hash: polynomial rolling hash mod prime capacity. */
size_t hash_primary(const char *key, size_t capacity) {
    size_t h = 0;
    const unsigned char *p = (const unsigned char *)key;
    if (!key || capacity == 0) {
        return 0;
    }
    while (*p != '\0') {
        h = (h * 31u + (size_t)(*p)) % capacity;
        p++;
    }
    return h;
}

/* Secondary step hash: guaranteed in [1, capacity - 1], coprime to prime capacity. */
size_t hash_secondary(const char *key, size_t capacity) {
    size_t h = 5381u;
    const unsigned char *p = (const unsigned char *)key;
    if (!key || capacity <= 1) {
        return 1;
    }
    while (*p != '\0') {
        h = h * 33u + (size_t)(*p);
        p++;
    }
    return 1u + (h % (capacity - 1u));
}

static void init_trace(HashProbeTrace *trace, const char *key, size_t capacity) {
    size_t i;
    if (!trace) {
        return;
    }
    copy_key_safe(trace->key, MM_HASH_KEY_MAX, key);
    trace->capacity = capacity;
    trace->h1 = hash_primary(key, capacity);
    trace->h2 = hash_secondary(key, capacity);
    trace->probes_recorded = 0;
    trace->total_probes = 0;
    trace->collisions = 0;
    trace->hit = false;
    trace->found_kind = HASH_KIND_NONE;
    trace->found_index = -1;
    for (i = 0; i < MM_HASH_TRACE_MAX; ++i) {
        trace->probe_indices[i] = 0;
    }
}

static void record_probe(HashProbeTrace *trace, size_t idx) {
    if (!trace) {
        return;
    }
    if (trace->probes_recorded < MM_HASH_TRACE_MAX) {
        trace->probe_indices[trace->probes_recorded] = idx;
        trace->probes_recorded++;
    }
    trace->total_probes++;
}

bool hash_table_init(HashTable *ht, size_t prime_capacity) {
    if (!ht) {
        return false;
    }
    ht->slots = NULL;
    ht->capacity = 0;
    ht->count = 0;

    if (prime_capacity < 3 || !hash_is_prime(prime_capacity)) {
        return false;
    }

    ht->slots = (HashSlot *)calloc(prime_capacity, sizeof(HashSlot));
    if (!ht->slots) {
        return false;
    }
    ht->capacity = prime_capacity;
    ht->count = 0;
    return true;
}

void hash_table_free(HashTable *ht) {
    if (!ht) {
        return;
    }
    free(ht->slots);
    ht->slots = NULL;
    ht->capacity = 0;
    ht->count = 0;
}

void hash_table_clear(HashTable *ht) {
    size_t i;
    if (!ht || !ht->slots) {
        return;
    }
    for (i = 0; i < ht->capacity; ++i) {
        ht->slots[i].key[0] = '\0';
        ht->slots[i].kind = HASH_KIND_NONE;
        ht->slots[i].index = -1;
        ht->slots[i].state = SLOT_EMPTY;
    }
    ht->count = 0;
}

bool hash_table_insert(HashTable *ht, const char *key, int kind, int index,
                       HashProbeTrace *trace_out) {
    size_t h1;
    size_t h2;
    size_t step;
    size_t first_deleted = (size_t)-1;

    if (!ht || !ht->slots || !key || key[0] == '\0' || strlen(key) >= MM_HASH_KEY_MAX) {
        return false;
    }

    h1 = hash_primary(key, ht->capacity);
    h2 = hash_secondary(key, ht->capacity);
    if (trace_out) {
        init_trace(trace_out, key, ht->capacity);
    }

    /* Bounded probe loop: at most capacity probes across the entire table. */
    for (step = 0; step < ht->capacity; ++step) {
        size_t pos = (h1 + step * h2) % ht->capacity;
        HashSlot *slot = &ht->slots[pos];
        record_probe(trace_out, pos);

        if (slot->state == SLOT_OCCUPIED) {
            if (strcmp(slot->key, key) == 0) {
                /* Key already exists: update payload in place. */
                slot->kind = kind;
                slot->index = index;
                if (trace_out) {
                    trace_out->hit = true;
                    trace_out->found_kind = kind;
                    trace_out->found_index = index;
                }
                return true;
            }
            if (trace_out) {
                trace_out->collisions++;
            }
        } else if (slot->state == SLOT_DELETED) {
            if (first_deleted == (size_t)-1) {
                first_deleted = pos;
            }
            if (trace_out) {
                trace_out->collisions++;
            }
        } else {
            /* Reached an empty slot; key is not in the table. */
            size_t target = (first_deleted != (size_t)-1) ? first_deleted : pos;
            HashSlot *dest = &ht->slots[target];
            copy_key_safe(dest->key, MM_HASH_KEY_MAX, key);
            dest->kind = kind;
            dest->index = index;
            dest->state = SLOT_OCCUPIED;
            ht->count++;
            if (trace_out) {
                trace_out->hit = true;
                trace_out->found_kind = kind;
                trace_out->found_index = index;
            }
            return true;
        }
    }

    /* Table was full of occupied/deleted slots; reuse deleted slot if found. */
    if (first_deleted != (size_t)-1) {
        HashSlot *dest = &ht->slots[first_deleted];
        copy_key_safe(dest->key, MM_HASH_KEY_MAX, key);
        dest->kind = kind;
        dest->index = index;
        dest->state = SLOT_OCCUPIED;
        ht->count++;
        if (trace_out) {
            trace_out->hit = true;
            trace_out->found_kind = kind;
            trace_out->found_index = index;
        }
        return true;
    }

    return false;
}

bool hash_table_lookup(const HashTable *ht, const char *key, int *kind_out,
                       int *index_out, HashProbeTrace *trace_out) {
    size_t h1;
    size_t h2;
    size_t step;

    if (!ht || !ht->slots || !key || key[0] == '\0') {
        if (trace_out) {
            init_trace(trace_out, key ? key : "", ht ? ht->capacity : 0);
        }
        return false;
    }

    h1 = hash_primary(key, ht->capacity);
    h2 = hash_secondary(key, ht->capacity);
    if (trace_out) {
        init_trace(trace_out, key, ht->capacity);
    }

    for (step = 0; step < ht->capacity; ++step) {
        size_t pos = (h1 + step * h2) % ht->capacity;
        const HashSlot *slot = &ht->slots[pos];
        record_probe(trace_out, pos);

        if (slot->state == SLOT_EMPTY) {
            return false;
        }
        if (slot->state == SLOT_OCCUPIED && strcmp(slot->key, key) == 0) {
            if (kind_out) {
                *kind_out = slot->kind;
            }
            if (index_out) {
                *index_out = slot->index;
            }
            if (trace_out) {
                trace_out->hit = true;
                trace_out->found_kind = slot->kind;
                trace_out->found_index = slot->index;
            }
            return true;
        }
        if (trace_out) {
            trace_out->collisions++;
        }
    }

    return false;
}

bool hash_table_remove(HashTable *ht, const char *key, HashProbeTrace *trace_out) {
    size_t h1;
    size_t h2;
    size_t step;

    if (!ht || !ht->slots || !key || key[0] == '\0') {
        return false;
    }

    h1 = hash_primary(key, ht->capacity);
    h2 = hash_secondary(key, ht->capacity);
    if (trace_out) {
        init_trace(trace_out, key, ht->capacity);
    }

    for (step = 0; step < ht->capacity; ++step) {
        size_t pos = (h1 + step * h2) % ht->capacity;
        HashSlot *slot = &ht->slots[pos];
        record_probe(trace_out, pos);

        if (slot->state == SLOT_EMPTY) {
            return false;
        }
        if (slot->state == SLOT_OCCUPIED && strcmp(slot->key, key) == 0) {
            slot->state = SLOT_DELETED;
            slot->key[0] = '\0';
            if (ht->count > 0) {
                ht->count--;
            }
            if (trace_out) {
                trace_out->hit = true;
                trace_out->found_kind = slot->kind;
                trace_out->found_index = slot->index;
            }
            return true;
        }
        if (trace_out) {
            trace_out->collisions++;
        }
    }

    return false;
}

const char *hash_kind_name(int kind) {
    switch (kind) {
        case HASH_KIND_EVIDENCE:      return "EVIDENCE";
        case HASH_KIND_SUSPECT:       return "SUSPECT";
        case HASH_KIND_LINK:          return "LINK";
        case HASH_KIND_METHOD:        return "METHOD";
        case HASH_KIND_CONTRADICTION: return "CONTRADICTION";
        case HASH_KIND_ACTION:        return "ACTION";
        default:                      return "NONE";
    }
}
