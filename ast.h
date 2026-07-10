/* ast.h — abstract syntax tree for language L (tagged unions, §5).
 *
 * Expressions and statements are separate node families. A program is a
 * flat list of top-level items, each either a function declaration or a
 * statement (§1.1: functions only at top level, no nesting). */
#ifndef AST_H
#define AST_H

#include "token.h"

/* Static types exist only syntactically; there is no type-checking pass. */
typedef enum { TYPE_INT, TYPE_STRING, TYPE_BOOL } Type;

/* ---- expressions ---------------------------------------------------- */
typedef enum {
    EXPR_INT,
    EXPR_STRING,
    EXPR_BOOL,
    EXPR_VAR,     /* bare identifier      */
    EXPR_CALL,    /* IDENT ( args )       */
    EXPR_UNARY,   /* ! or - (prefix)      */
    EXPR_BINARY   /* left <op> right      */
} ExprKind;

typedef struct Expr Expr;

struct Expr {
    ExprKind kind;
    int      line;
    union {
        long int_val;                              /* EXPR_INT    */
        char *str_val;                             /* EXPR_STRING */
        int   bool_val;                            /* EXPR_BOOL   */
        char *var_name;                            /* EXPR_VAR    */
        struct { char *name; Expr **args; int argc; } call;   /* EXPR_CALL */
        struct { TokKind op; Expr *operand; } unary;        /* EXPR_UNARY */
        struct { TokKind op; Expr *left, *right; } binary;  /* EXPR_BINARY */
    } as;
};

/* ---- statements ----------------------------------------------------- */
typedef enum {
    STMT_VARDECL,
    STMT_ASSIGN,
    STMT_IF,
    STMT_WHILE,
    STMT_RETURN,
    STMT_EXPR
} StmtKind;

typedef struct Stmt Stmt;

/* A block owns a heap array of statement pointers. */
typedef struct {
    Stmt **stmts;
    int    count;
} Block;

struct Stmt {
    StmtKind kind;
    int      line;
    union {
        struct { char *name; Type type; Expr *init; } vardecl;   /* STMT_VARDECL */
        struct { char *name; Expr *value; } assign;              /* STMT_ASSIGN  */
        struct { Expr *cond; Block *then_blk; Block *else_blk; } if_; /* STMT_IF (else_blk NULL if absent) */
        struct { Expr *cond; Block *body; } while_;              /* STMT_WHILE   */
        Expr *ret;                                               /* STMT_RETURN  */
        Expr *expr;                                              /* STMT_EXPR    */
    } as;
};

/* ---- function declarations & program -------------------------------- */
typedef struct {
    char *name;
    Type  type;
} Param;

typedef struct {
    char  *name;
    Param *params;
    int    param_count;
    Type   return_type;
    Block *body;
} FunDecl;

typedef enum { ITEM_FUN, ITEM_STMT } ItemKind;

typedef struct {
    ItemKind kind;
    union {
        FunDecl *fun;
        Stmt    *stmt;
    } as;
} TopLevelItem;

typedef struct {
    TopLevelItem *items;
    int           count;
} Program;

const char *type_name(Type t);

#endif /* AST_H */
