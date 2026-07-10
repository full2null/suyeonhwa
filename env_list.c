/* env_list.c — environment backed by a singly linked list (§4.1).
 *
 * find: sequential scan from the head. Average and worst case O(N).
 * define: must scan the whole list to reject duplicates, THEN prepend.
 *   The duplicate check is what makes define O(N) here rather than O(1) —
 *   this is the intended, analyzed behavior (§3.2). */
#include "environment.h"
#include "util.h"

#include <stdlib.h>
#include <string.h>

typedef struct ListNode {
    char            *name;
    Value            val;
    struct ListNode *next;
} ListNode;

typedef struct {
    ListNode *head;
} ListEnv;

static void *list_create(void) {
    ListEnv *e = (ListEnv *)malloc(sizeof(ListEnv));
    e->head = NULL;
    return e;
}

/* Scan for a node with the given name (the shared "find"). */
static ListNode *list_find(ListEnv *e, const char *name) {
    for (ListNode *n = e->head; n; n = n->next)
        if (strcmp(n->name, name) == 0) return n;
    return NULL;
}

static int list_define(void *data, const char *name, Value val) {
    ListEnv *e = (ListEnv *)data;
    if (list_find(e, name)) return 0;              /* duplicate -> reject */
    ListNode *n = (ListNode *)malloc(sizeof(ListNode));
    n->name = dup_str(name);
    n->val = val;
    n->next = e->head;                             /* O(1) prepend */
    e->head = n;
    return 1;
}

static int list_lookup(void *data, const char *name, Value *out) {
    ListNode *n = list_find((ListEnv *)data, name);
    if (!n) return 0;
    *out = n->val;
    return 1;
}

static int list_assign(void *data, const char *name, Value val) {
    ListNode *n = list_find((ListEnv *)data, name);
    if (!n) return 0;
    n->val = val;
    return 1;
}

const EnvOps ENV_LIST_OPS = {
    list_create, list_define, list_lookup, list_assign, "list"
};
