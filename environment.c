/* environment.c — generic scope-chain wrapper over the backend vtables.
 *
 * The scope model is exactly two levels (§2): a single global scope plus one
 * local scope per function call. define touches only the current scope;
 * lookup/assign walk outward to the parent (global) if not found locally. */
#include "environment.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const EnvOps *env_ops_by_name(const char *name) {
    if (strcmp(name, "list") == 0) return &ENV_LIST_OPS;
    if (strcmp(name, "hash") == 0) return &ENV_HASH_OPS;
    if (strcmp(name, "bst") == 0)  return &ENV_BST_OPS;
    if (strcmp(name, "avl") == 0)  return &ENV_AVL_OPS;
    return NULL;
}

Env *env_create(const EnvOps *ops, Env *parent) {
    Env *e = (Env *)malloc(sizeof(Env));
    e->ops = ops;
    e->data = ops->create();
    e->parent = parent;
    return e;
}

void env_define(Env *env, const char *name, Value val) {
    /* Duplicate check is scoped to THIS scope only (§3.1: "same scope"),
     * which lets a function parameter legitimately shadow a global. */
    if (!env->ops->define(env->data, name, val)) {
        fprintf(stderr, "Runtime error: variable '%s' already defined in this scope\n", name);
        exit(1);
    }
}

Value env_lookup(Env *env, const char *name) {
    Value out;
    for (Env *e = env; e != NULL; e = e->parent) {
        if (e->ops->lookup(e->data, name, &out)) return out;
    }
    fprintf(stderr, "Runtime error: undefined variable '%s'\n", name);
    exit(1);
}

void env_assign(Env *env, const char *name, Value val) {
    for (Env *e = env; e != NULL; e = e->parent) {
        if (e->ops->assign(e->data, name, val)) return;
    }
    fprintf(stderr, "Runtime error: assignment to undefined variable '%s'\n", name);
    exit(1);
}
