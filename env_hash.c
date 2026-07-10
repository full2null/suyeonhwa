/* env_hash.c — environment backed by a hand-written hash map (§4, §4.2).
 *
 * Hash function: djb2 over the key bytes. Collision resolution: separate
 * chaining (each bucket is a singly linked list). Average find/insert O(1);
 * worst case O(N) if every key lands in one bucket.
 *
 * Rehashing: when the load factor (count / nbuckets) exceeds 0.75 the table
 * doubles and all entries are re-bucketed. This keeps chains short so the
 * average O(1) behavior actually shows up in the benchmark. */
#include "environment.h"
#include "util.h"

#include <stdlib.h>
#include <string.h>

typedef struct HNode {
    char         *name;
    Value         val;
    unsigned long hash;   /* cached djb2 of name, speeds rehash + compare */
    struct HNode *next;
} HNode;

typedef struct {
    HNode **buckets;
    size_t  nbuckets;
    size_t  count;
} HashEnv;

#define HASH_INIT_BUCKETS 16u
#define HASH_MAX_LOAD     0.75

/* djb2 (Dan Bernstein): h = h*33 + c. Simple, well-behaved on short idents. */
static unsigned long djb2(const char *s) {
    unsigned long h = 5381;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++)
        h = ((h << 5) + h) + *p;
    return h;
}

static void *hash_create(void) {
    HashEnv *e = (HashEnv *)malloc(sizeof(HashEnv));
    e->nbuckets = HASH_INIT_BUCKETS;
    e->count = 0;
    e->buckets = (HNode **)calloc(e->nbuckets, sizeof(HNode *));
    return e;
}

/* Grow and re-bucket. Nodes are relinked (no re-allocation of nodes). */
static void hash_rehash(HashEnv *e) {
    size_t new_n = e->nbuckets * 2;
    HNode **nb = (HNode **)calloc(new_n, sizeof(HNode *));
    for (size_t i = 0; i < e->nbuckets; i++) {
        HNode *n = e->buckets[i];
        while (n) {
            HNode *next = n->next;
            size_t idx = (size_t)(n->hash % new_n);
            n->next = nb[idx];
            nb[idx] = n;
            n = next;
        }
    }
    free(e->buckets);
    e->buckets = nb;
    e->nbuckets = new_n;
}

/* Locate a node by name within its bucket chain (the shared "find"). */
static HNode *hash_find(HashEnv *e, const char *name, unsigned long h) {
    size_t idx = (size_t)(h % e->nbuckets);
    for (HNode *n = e->buckets[idx]; n; n = n->next)
        if (n->hash == h && strcmp(n->name, name) == 0) return n;
    return NULL;
}

static int hash_define(void *data, const char *name, Value val) {
    HashEnv *e = (HashEnv *)data;
    unsigned long h = djb2(name);
    if (hash_find(e, name, h)) return 0;             /* duplicate */

    if ((double)(e->count + 1) > HASH_MAX_LOAD * (double)e->nbuckets)
        hash_rehash(e);

    size_t idx = (size_t)(h % e->nbuckets);
    HNode *n = (HNode *)malloc(sizeof(HNode));
    n->name = dup_str(name);
    n->val = val;
    n->hash = h;
    n->next = e->buckets[idx];
    e->buckets[idx] = n;
    e->count++;
    return 1;
}

static int hash_lookup(void *data, const char *name, Value *out) {
    HashEnv *e = (HashEnv *)data;
    HNode *n = hash_find(e, name, djb2(name));
    if (!n) return 0;
    *out = n->val;
    return 1;
}

static int hash_assign(void *data, const char *name, Value val) {
    HashEnv *e = (HashEnv *)data;
    HNode *n = hash_find(e, name, djb2(name));
    if (!n) return 0;
    n->val = val;
    return 1;
}

const EnvOps ENV_HASH_OPS = {
    hash_create, hash_define, hash_lookup, hash_assign, "hash"
};
