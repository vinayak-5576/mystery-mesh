#ifndef MYSTERYMESH_HASH_H
#define MYSTERYMESH_HASH_H

#include <stdbool.h>
#include <stddef.h>

#define MM_HASH_KEY_MAX   32
#define MM_HASH_TRACE_MAX 64

typedef enum HashEntryKind {
    HASH_KIND_NONE = 0,
    HASH_KIND_EVIDENCE = 1,
    HASH_KIND_SUSPECT = 2,
    HASH_KIND_LINK = 3,
    HASH_KIND_METHOD = 4,
    HASH_KIND_CONTRADICTION = 5,
    HASH_KIND_ACTION = 6
} HashEntryKind;

typedef enum HashSlotState {
    SLOT_EMPTY = 0,
    SLOT_OCCUPIED = 1,
    SLOT_DELETED = 2
} HashSlotState;

typedef struct HashSlot {
    char key[MM_HASH_KEY_MAX];
    int kind;
    int index;
    HashSlotState state;
} HashSlot;

typedef struct HashTable {
    HashSlot *slots;
    size_t capacity; /* Always prime >= 3 */
    size_t count;
} HashTable;

typedef struct HashProbeTrace {
    char key[MM_HASH_KEY_MAX];
    size_t capacity;
    size_t h1;
    size_t h2;
    size_t probe_indices[MM_HASH_TRACE_MAX];
    size_t probes_recorded;
    size_t total_probes;
    size_t collisions;
    bool hit;
    int found_kind;
    int found_index;
} HashProbeTrace;

bool hash_is_prime(size_t n);
size_t hash_next_prime(size_t min_n);
size_t hash_primary(const char *key, size_t capacity);
size_t hash_secondary(const char *key, size_t capacity);

bool hash_table_init(HashTable *ht, size_t prime_capacity);
void hash_table_free(HashTable *ht);
void hash_table_clear(HashTable *ht);

bool hash_table_insert(HashTable *ht, const char *key, int kind, int index,
                       HashProbeTrace *trace_out);
bool hash_table_lookup(const HashTable *ht, const char *key, int *kind_out,
                       int *index_out, HashProbeTrace *trace_out);
bool hash_table_remove(HashTable *ht, const char *key, HashProbeTrace *trace_out);

const char *hash_kind_name(int kind);

#endif /* MYSTERYMESH_HASH_H */
