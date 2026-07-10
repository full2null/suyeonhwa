/* env_avl.c — environment backed by a self-balancing AVL tree (§4, §4.1).
 *
 * Keys ordered by strcmp, like the plain BST, but every insertion restores
 * the AVL balance condition (|balance factor| <= 1 at every node) via single
 * or double rotations. Height is therefore Theta(log N) regardless of insert
 * order, so find/insert stay O(log N) even for sorted input — the exact case
 * that degrades the plain BST.
 *
 * Only insert + search are implemented; the language has no variable deletion
 * (§4.1), so deletion/rebalancing-on-delete is intentionally omitted.
 *
 * INVARIANT CHECKER (§7.2): guarded by DEBUG_AVL. In a debug build it runs
 * after every insert (O(N)) to prove balance + BST ordering. In the
 * benchmark build the macro is undefined, so every check compiles away to
 * nothing — the O(N) checker must not pollute the O(log N) measurement. */
#include "environment.h"
#include "util.h"

#include <stdlib.h>
#include <string.h>

typedef struct ANode {
    char         *name;
    Value         val;
    int           height;          /* height of this subtree (leaf = 1) */
    struct ANode *left, *right;
} ANode;

typedef struct {
    ANode *root;
    int    last_inserted;          /* scratch: set by recursive insert */
} AvlEnv;

static void *avl_create(void) {
    AvlEnv *e = (AvlEnv *)malloc(sizeof(AvlEnv));
    e->root = NULL;
    e->last_inserted = 0;
    return e;
}

static int height(ANode *n) { return n ? n->height : 0; }
static int max_int(int a, int b) { return a > b ? a : b; }

static ANode *avl_new_node(const char *name, Value val) {
    ANode *n = (ANode *)malloc(sizeof(ANode));
    n->name = dup_str(name);
    n->val = val;
    n->height = 1;
    n->left = n->right = NULL;
    return n;
}

static void update_height(ANode *n) {
    n->height = 1 + max_int(height(n->left), height(n->right));
}

static int balance_factor(ANode *n) {
    return n ? height(n->left) - height(n->right) : 0;
}

/* Right rotation around y (fixes left-heavy). Returns new subtree root. */
static ANode *rotate_right(ANode *y) {
    ANode *x = y->left;
    ANode *t2 = x->right;
    x->right = y;
    y->left = t2;
    update_height(y);   /* y first: it is now the lower node */
    update_height(x);
    return x;
}

/* Left rotation around x (fixes right-heavy). Returns new subtree root. */
static ANode *rotate_left(ANode *x) {
    ANode *y = x->right;
    ANode *t2 = y->left;
    y->left = x;
    x->right = t2;
    update_height(x);
    update_height(y);
    return y;
}

/* Rebalance node after an insert below it, using the four AVL cases. */
static ANode *rebalance(ANode *n) {
    update_height(n);
    int bf = balance_factor(n);

    if (bf > 1) {                         /* left heavy */
        if (balance_factor(n->left) < 0)  /* LR: left child right-heavy */
            n->left = rotate_left(n->left);
        return rotate_right(n);           /* LL (or after LR fix) */
    }
    if (bf < -1) {                        /* right heavy */
        if (balance_factor(n->right) > 0) /* RL: right child left-heavy */
            n->right = rotate_right(n->right);
        return rotate_left(n);            /* RR (or after RL fix) */
    }
    return n;                             /* already balanced */
}

/* Recursive insert. On duplicate, leaves the tree unchanged and records
 * last_inserted = 0; otherwise inserts and rebalances on the way up. */
static ANode *avl_insert(AvlEnv *e, ANode *n, const char *name, Value val) {
    if (!n) {
        e->last_inserted = 1;
        return avl_new_node(name, val);
    }
    int c = strcmp(name, n->name);
    if (c == 0) {
        e->last_inserted = 0;             /* duplicate: no change */
        return n;
    } else if (c < 0) {
        n->left = avl_insert(e, n->left, name, val);
    } else {
        n->right = avl_insert(e, n->right, name, val);
    }
    return rebalance(n);
}

/* ---- invariant checker (compiled only in debug builds, §7.2) -------- */
#ifdef DEBUG_AVL
#include <stdio.h>

/* Returns subtree height, aborts if any balance factor is out of range or a
 * stored height is inconsistent. */
static int avl_check_balance(ANode *n) {
    if (!n) return 0;
    int hl = avl_check_balance(n->left);
    int hr = avl_check_balance(n->right);
    int bf = hl - hr;
    if (bf < -1 || bf > 1) {
        fprintf(stderr, "AVL INVARIANT VIOLATION: balance factor %d at '%s'\n", bf, n->name);
        abort();
    }
    int h = 1 + max_int(hl, hr);
    if (n->height != h) {
        fprintf(stderr, "AVL INVARIANT VIOLATION: stored height %d != %d at '%s'\n",
                n->height, h, n->name);
        abort();
    }
    return h;
}

/* Verifies inorder traversal is strictly increasing by strcmp (BST property).
 * *prev holds the previously visited key (NULL at start). */
static void avl_check_sorted(ANode *n, const char **prev) {
    if (!n) return;
    avl_check_sorted(n->left, prev);
    if (*prev && strcmp(*prev, n->name) >= 0) {
        fprintf(stderr, "AVL INVARIANT VIOLATION: inorder not sorted ('%s' after '%s')\n",
                n->name, *prev);
        abort();
    }
    *prev = n->name;
    avl_check_sorted(n->right, prev);
}

static void avl_check_invariants(AvlEnv *e) {
    avl_check_balance(e->root);
    const char *prev = NULL;
    avl_check_sorted(e->root, &prev);
}
#endif /* DEBUG_AVL */

static int avl_define(void *data, const char *name, Value val) {
    AvlEnv *e = (AvlEnv *)data;
    e->last_inserted = 0;
    e->root = avl_insert(e, e->root, name, val);
#ifdef DEBUG_AVL
    /* Validate the whole tree after every insertion (O(N)); debug only. */
    avl_check_invariants(e);
#endif
    return e->last_inserted;
}

static ANode *avl_find(AvlEnv *e, const char *name) {
    ANode *n = e->root;
    while (n) {
        int c = strcmp(name, n->name);
        if (c == 0) return n;
        n = (c < 0) ? n->left : n->right;
    }
    return NULL;
}

static int avl_lookup(void *data, const char *name, Value *out) {
    ANode *n = avl_find((AvlEnv *)data, name);
    if (!n) return 0;
    *out = n->val;
    return 1;
}

static int avl_assign(void *data, const char *name, Value val) {
    ANode *n = avl_find((AvlEnv *)data, name);
    if (!n) return 0;
    n->val = val;
    return 1;
}

const EnvOps ENV_AVL_OPS = {
    avl_create, avl_define, avl_lookup, avl_assign, "avl"
};
