/* env_bst.c — environment backed by an unbalanced binary search tree (§4).
 *
 * Keys are ordered by strcmp. A single descent serves as both the search
 * and, on define, the duplicate check + insertion point — so the duplicate
 * contract costs nothing extra here (§3.2).
 *
 * Average O(log N), but NO rebalancing: inserting keys in sorted order
 * (v0001, v0002, ...) builds a right-leaning chain and degrades find to
 * O(N). Demonstrating that degeneracy against AVL is a benchmark goal (§4). */
#include "environment.h"
#include "util.h"

#include <stdlib.h>
#include <string.h>

typedef struct BNode {
    char         *name;
    Value         val;
    struct BNode *left, *right;
} BNode;

typedef struct {
    BNode *root;
} BstEnv;

static void *bst_create(void) {
    BstEnv *e = (BstEnv *)malloc(sizeof(BstEnv));
    e->root = NULL;
    return e;
}

static BNode *bst_new_node(const char *name, Value val) {
    BNode *n = (BNode *)malloc(sizeof(BNode));
    n->name = dup_str(name);
    n->val = val;
    n->left = n->right = NULL;
    return n;
}

/* Insert (name,val). Returns 1 if inserted, 0 if the key already exists.
 * A single root-to-leaf descent does search + duplicate check + insert. */
static int bst_define(void *data, const char *name, Value val) {
    BstEnv *e = (BstEnv *)data;
    BNode **link = &e->root;
    while (*link) {
        int c = strcmp(name, (*link)->name);
        if (c == 0) return 0;                 /* duplicate */
        link = (c < 0) ? &(*link)->left : &(*link)->right;
    }
    *link = bst_new_node(name, val);
    return 1;
}

/* Shared find: descend by strcmp comparisons. */
static BNode *bst_find(BstEnv *e, const char *name) {
    BNode *n = e->root;
    while (n) {
        int c = strcmp(name, n->name);
        if (c == 0) return n;
        n = (c < 0) ? n->left : n->right;
    }
    return NULL;
}

static int bst_lookup(void *data, const char *name, Value *out) {
    BNode *n = bst_find((BstEnv *)data, name);
    if (!n) return 0;
    *out = n->val;
    return 1;
}

static int bst_assign(void *data, const char *name, Value val) {
    BNode *n = bst_find((BstEnv *)data, name);
    if (!n) return 0;
    n->val = val;
    return 1;
}

const EnvOps ENV_BST_OPS = {
    bst_create, bst_define, bst_lookup, bst_assign, "bst"
};
