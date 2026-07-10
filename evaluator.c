/* evaluator.c — recursive tree-walking interpreter (§2).
 *
 * Design decisions dictated by the spec:
 *  - Function calls ride the C call stack (no explicit interpreter stack).
 *  - Two-level scope only: one global scope + one local scope per call.
 *  - No static type checking; type misuse is undefined behavior (§1.2).
 *  - Errors print to stderr and exit immediately; no exceptions (§6). */
#include "evaluator.h"
#include "builtins.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Interpreter context threaded through evaluation. */
typedef struct {
    FunDecl **funcs;
    int       func_count;
    Env      *global;
    const EnvOps *ops;
} Interp;

/* Statement execution returns a control-flow signal so `return` can unwind
 * out of nested blocks without setjmp/longjmp. */
typedef enum { FLOW_NORMAL, FLOW_RETURN } Flow;

static Value eval_expr(Interp *I, Expr *e, Env *env);
static Flow  exec_block(Interp *I, Block *b, Env *env, Value *ret);
static Flow  exec_stmt(Interp *I, Stmt *s, Env *env, Value *ret);

static void rt_error(int line, const char *msg) {
    fprintf(stderr, "Runtime error (line %d): %s\n", line, msg);
    exit(1);
}

static int is_truthy(Value v) {
    if (v.type == VAL_BOOL) return v.as.b;
    if (v.type == VAL_INT)  return v.as.i != 0;
    return v.as.s && v.as.s[0]; /* nonempty string */
}

/* ---- function lookup ------------------------------------------------ */
static FunDecl *find_func(Interp *I, const char *name) {
    for (int i = 0; i < I->func_count; i++)
        if (strcmp(I->funcs[i]->name, name) == 0) return I->funcs[i];
    return NULL;
}

/* ---- calling a user-defined function -------------------------------- */
static Value call_user(Interp *I, FunDecl *f, Value *args, int argc, int line) {
    if (argc != f->param_count)
        rt_error(line, "wrong number of arguments in function call");

    /* New local scope, chained under the global scope (§2). */
    Env *local = env_create(I->ops, I->global);
    for (int i = 0; i < f->param_count; i++)
        env_define(local, f->params[i].name, args[i]);

    Value ret;
    Flow flow = exec_block(I, f->body, local, &ret);
    if (flow != FLOW_RETURN)
        rt_error(line, "function returned no value");
    return ret;
}

/* ---- expression evaluation ------------------------------------------ */
static Value eval_binary(Interp *I, Expr *e, Env *env) {
    TokKind op = e->as.binary.op;

    /* Short-circuit logical operators. */
    if (op == TOK_AND) {
        Value l = eval_expr(I, e->as.binary.left, env);
        if (!is_truthy(l)) return val_bool(0);
        return val_bool(is_truthy(eval_expr(I, e->as.binary.right, env)));
    }
    if (op == TOK_OR) {
        Value l = eval_expr(I, e->as.binary.left, env);
        if (is_truthy(l)) return val_bool(1);
        return val_bool(is_truthy(eval_expr(I, e->as.binary.right, env)));
    }

    Value l = eval_expr(I, e->as.binary.left, env);
    Value r = eval_expr(I, e->as.binary.right, env);

    switch (op) {
        case TOK_PLUS:  return val_int(l.as.i + r.as.i);
        case TOK_MINUS: return val_int(l.as.i - r.as.i);
        case TOK_STAR:  return val_int(l.as.i * r.as.i);
        case TOK_SLASH:
            if (r.as.i == 0) rt_error(e->line, "division by zero");
            return val_int(l.as.i / r.as.i);  /* C trunc-toward-zero (§1.2) */
        case TOK_LT:  return val_bool(l.as.i <  r.as.i);
        case TOK_GT:  return val_bool(l.as.i >  r.as.i);
        case TOK_LE:  return val_bool(l.as.i <= r.as.i);
        case TOK_GE:  return val_bool(l.as.i >= r.as.i);
        case TOK_EQ:
        case TOK_NEQ: {
            int eq;
            if (l.type == VAL_STRING && r.type == VAL_STRING)
                eq = strcmp(l.as.s, r.as.s) == 0;
            else if (l.type == VAL_BOOL || r.type == VAL_BOOL)
                eq = (is_truthy(l) == is_truthy(r));
            else
                eq = (l.as.i == r.as.i);
            return val_bool(op == TOK_EQ ? eq : !eq);
        }
        default:
            rt_error(e->line, "unknown binary operator");
            return val_int(0); /* unreachable */
    }
}

static Value eval_expr(Interp *I, Expr *e, Env *env) {
    switch (e->kind) {
        case EXPR_INT:    return val_int(e->as.int_val);
        case EXPR_STRING: return val_str(e->as.str_val);
        case EXPR_BOOL:   return val_bool(e->as.bool_val);
        case EXPR_VAR:    return env_lookup(env, e->as.var_name);
        case EXPR_UNARY: {
            Value v = eval_expr(I, e->as.unary.operand, env);
            if (e->as.unary.op == TOK_MINUS) return val_int(-v.as.i);
            if (e->as.unary.op == TOK_BANG)  return val_bool(!is_truthy(v));
            rt_error(e->line, "unknown unary operator");
            return val_int(0);
        }
        case EXPR_BINARY: return eval_binary(I, e, env);
        case EXPR_CALL: {
            /* Evaluate arguments left to right. */
            int argc = e->as.call.argc;
            Value *args = argc ? (Value *)malloc((size_t)argc * sizeof(Value)) : NULL;
            for (int i = 0; i < argc; i++)
                args[i] = eval_expr(I, e->as.call.args[i], env);

            if (builtin_is(e->as.call.name))
                return builtin_call(e->as.call.name, args, argc);

            FunDecl *f = find_func(I, e->as.call.name);
            if (!f) rt_error(e->line, "call to undefined function");
            return call_user(I, f, args, argc, e->line);
        }
    }
    rt_error(e->line, "malformed expression");
    return val_int(0);
}

/* ---- statement execution -------------------------------------------- */
static Flow exec_stmt(Interp *I, Stmt *s, Env *env, Value *ret) {
    switch (s->kind) {
        case STMT_VARDECL:
            env_define(env, s->as.vardecl.name,
                       eval_expr(I, s->as.vardecl.init, env));
            return FLOW_NORMAL;
        case STMT_ASSIGN:
            env_assign(env, s->as.assign.name,
                       eval_expr(I, s->as.assign.value, env));
            return FLOW_NORMAL;
        case STMT_IF:
            if (is_truthy(eval_expr(I, s->as.if_.cond, env)))
                return exec_block(I, s->as.if_.then_blk, env, ret);
            else if (s->as.if_.else_blk)
                return exec_block(I, s->as.if_.else_blk, env, ret);
            return FLOW_NORMAL;
        case STMT_WHILE:
            while (is_truthy(eval_expr(I, s->as.while_.cond, env))) {
                Flow flow = exec_block(I, s->as.while_.body, env, ret);
                if (flow == FLOW_RETURN) return FLOW_RETURN;
            }
            return FLOW_NORMAL;
        case STMT_RETURN:
            *ret = eval_expr(I, s->as.ret, env);
            return FLOW_RETURN;
        case STMT_EXPR:
            eval_expr(I, s->as.expr, env);  /* value discarded (§1.2) */
            return FLOW_NORMAL;
    }
    return FLOW_NORMAL;
}

static Flow exec_block(Interp *I, Block *b, Env *env, Value *ret) {
    /* NOTE: blocks do not open a new scope in this 2-level model; variables
     * declared inside if/while live in the enclosing function (or global)
     * scope. This keeps the scope chain at depth 2 as specified (§2). */
    for (int i = 0; i < b->count; i++) {
        Flow flow = exec_stmt(I, b->stmts[i], env, ret);
        if (flow == FLOW_RETURN) return FLOW_RETURN;
    }
    return FLOW_NORMAL;
}

void run_program(Program *prog, const EnvOps *ops) {
    Interp I;
    I.funcs = NULL;
    I.func_count = 0;
    I.ops = ops;
    I.global = env_create(ops, NULL);

    /* Pass 1: register all top-level functions (enables forward references). */
    int cap = 0;
    for (int i = 0; i < prog->count; i++) {
        if (prog->items[i].kind == ITEM_FUN) {
            if (I.func_count == cap) {
                cap = cap ? cap * 2 : 8;
                I.funcs = (FunDecl **)realloc(I.funcs, (size_t)cap * sizeof(FunDecl *));
            }
            I.funcs[I.func_count++] = prog->items[i].as.fun;
        }
    }

    /* Pass 2: execute top-level statements in source order. */
    Value ret;
    for (int i = 0; i < prog->count; i++) {
        if (prog->items[i].kind == ITEM_STMT) {
            Flow flow = exec_stmt(&I, prog->items[i].as.stmt, I.global, &ret);
            if (flow == FLOW_RETURN) {
                fprintf(stderr, "Runtime error: 'return' outside of a function\n");
                exit(1);
            }
        }
    }
}
