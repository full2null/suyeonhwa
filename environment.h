/* environment.h — the abstract environment interface (§3).
 *
 * This is the pivot of the whole project: the evaluator talks ONLY to
 * env_define / env_lookup / env_assign and never sees the underlying data
 * structure. Each concrete backend (list/hash/bst/avl) supplies an EnvOps
 * vtable of single-scope primitives; the generic wrapper here adds the
 * two-level scope chain (local -> global) and the failure contract (§3.1).
 *
 * Complexity note (§3.2): all three operations are dominated by a "find".
 *   - define  = find-for-duplicate + insert   (list: O(N); bst/avl: one descent)
 *   - lookup  = find
 *   - assign  = find + update
 * So define(dup-checked) on a linked list is O(N), NOT O(1). Intended. */
#ifndef ENVIRONMENT_H
#define ENVIRONMENT_H

#include "value.h"

/* Single-scope primitive operations implemented by each backend.
 * The backend does exactly ONE structural traversal per call so that the
 * measured cost reflects the data structure's true find/insert complexity. */
typedef struct {
    void *(*create)(void);
    /* Insert (name,val) into this scope. Returns 1 if inserted, 0 if a
     * binding with the same name already exists (duplicate — not inserted). */
    int (*define)(void *data, const char *name, Value val);
    /* Look up name in this scope only. Returns 1 and writes *out if found. */
    int (*lookup)(void *data, const char *name, Value *out);
    /* Update existing binding in this scope only. Returns 1 if updated. */
    int (*assign)(void *data, const char *name, Value val);
    const char *label;   /* "list" | "hash" | "bst" | "avl" */
} EnvOps;

/* A scope: a backend data structure plus a link to the enclosing scope. */
typedef struct Env {
    const EnvOps *ops;
    void         *data;
    struct Env   *parent;   /* NULL for the global scope */
} Env;

/* The four backend vtables (defined in env_list.c / env_hash.c / ...). */
extern const EnvOps ENV_LIST_OPS;
extern const EnvOps ENV_HASH_OPS;
extern const EnvOps ENV_BST_OPS;
extern const EnvOps ENV_AVL_OPS;

/* Select a backend by command-line name, or NULL if unknown. */
const EnvOps *env_ops_by_name(const char *name);

/* Create a scope using the given backend, chained under `parent`. */
Env *env_create(const EnvOps *ops, Env *parent);

/* Generic operations enforcing the §3.1 failure contract:
 *   define : duplicate in the SAME scope -> error + exit
 *   lookup : name not found in any scope -> error + exit
 *   assign : name not found in any scope -> error + exit */
void  env_define(Env *env, const char *name, Value val);
Value env_lookup(Env *env, const char *name);
void  env_assign(Env *env, const char *name, Value val);

#endif /* ENVIRONMENT_H */
