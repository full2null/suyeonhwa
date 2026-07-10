/* parser.c — recursive-descent parser for language L (§1.1).
 *
 * The expression grammar is a precedence ladder; each `{ ... }` repetition
 * is compiled to a left-folding while loop, giving left associativity for
 * all binary operators. Unary prefix operators recurse (right assoc). */
#include "parser.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    Token *toks;
    int    count;
    int    pos;
} Parser;

/* --- error / token helpers ------------------------------------------- */
static void perror_at(Parser *p, const char *msg) {
    Token *t = &p->toks[p->pos];
    fprintf(stderr, "Parse error (line %d): %s (got '%s')\n",
            t->line, msg, token_type_name(t->type));
    exit(1);
}

static Token *peek(Parser *p)  { return &p->toks[p->pos]; }
static Token *advance(Parser *p) {
    Token *t = &p->toks[p->pos];
    if (t->type != TOK_EOF) p->pos++;
    return t;
}
static int check(Parser *p, TokKind type) { return peek(p)->type == type; }
static int match(Parser *p, TokKind type) {
    if (check(p, type)) { advance(p); return 1; }
    return 0;
}
static Token *expect(Parser *p, TokKind type, const char *what) {
    if (!check(p, type)) perror_at(p, what);
    return advance(p);
}

/* --- small allocators ------------------------------------------------ */
static Expr *new_expr(ExprKind kind, int line) {
    Expr *e = (Expr *)calloc(1, sizeof(Expr));
    e->kind = kind;
    e->line = line;
    return e;
}
static Stmt *new_stmt(StmtKind kind, int line) {
    Stmt *s = (Stmt *)calloc(1, sizeof(Stmt));
    s->kind = kind;
    s->line = line;
    return s;
}

/* forward decls */
static Expr *parse_expression(Parser *p);
static Block *parse_block(Parser *p);
static Stmt *parse_statement(Parser *p);

/* --- types ----------------------------------------------------------- */
static Type parse_type(Parser *p) {
    Token *t = advance(p);
    switch (t->type) {
        case TOK_TYPE_INT:    return TYPE_INT;
        case TOK_TYPE_STRING: return TYPE_STRING;
        case TOK_TYPE_BOOL:   return TYPE_BOOL;
        default:
            p->pos--;  /* report at this token */
            perror_at(p, "expected a type (Int/String/Bool)");
            return TYPE_INT; /* unreachable */
    }
}

/* --- expressions (precedence ladder) --------------------------------- */

/* primary = INT | STRING | BOOL | IDENT ["(" args ")"] | "(" expr ")" */
static Expr *parse_primary(Parser *p) {
    Token *t = peek(p);
    switch (t->type) {
        case TOK_INT: {
            advance(p);
            Expr *e = new_expr(EXPR_INT, t->line);
            e->as.int_val = t->int_val;
            return e;
        }
        case TOK_STRING: {
            advance(p);
            Expr *e = new_expr(EXPR_STRING, t->line);
            e->as.str_val = t->str_val;
            return e;
        }
        case TOK_TRUE:
        case TOK_FALSE: {
            advance(p);
            Expr *e = new_expr(EXPR_BOOL, t->line);
            e->as.bool_val = (t->type == TOK_TRUE);
            return e;
        }
        case TOK_IDENT: {
            advance(p);
            if (match(p, TOK_LPAREN)) {
                /* function call */
                Expr *e = new_expr(EXPR_CALL, t->line);
                e->as.call.name = t->str_val;
                e->as.call.args = NULL;
                e->as.call.argc = 0;
                int cap = 0;
                if (!check(p, TOK_RPAREN)) {
                    do {
                        Expr *arg = parse_expression(p);
                        if (e->as.call.argc == cap) {
                            cap = cap ? cap * 2 : 4;
                            e->as.call.args = (Expr **)realloc(
                                e->as.call.args, (size_t)cap * sizeof(Expr *));
                        }
                        e->as.call.args[e->as.call.argc++] = arg;
                    } while (match(p, TOK_COMMA));
                }
                expect(p, TOK_RPAREN, "expected ')' after arguments");
                return e;
            }
            /* bare variable reference */
            Expr *e = new_expr(EXPR_VAR, t->line);
            e->as.var_name = t->str_val;
            return e;
        }
        case TOK_LPAREN: {
            advance(p);
            Expr *e = parse_expression(p);
            expect(p, TOK_RPAREN, "expected ')' after grouped expression");
            return e;
        }
        default:
            perror_at(p, "expected an expression");
            return NULL; /* unreachable */
    }
}

/* unary = ("!" | "-") unary | primary   (right associative) */
static Expr *parse_unary(Parser *p) {
    if (check(p, TOK_BANG) || check(p, TOK_MINUS)) {
        Token *op = advance(p);
        Expr *operand = parse_unary(p);
        Expr *e = new_expr(EXPR_UNARY, op->line);
        e->as.unary.op = op->type;
        e->as.unary.operand = operand;
        return e;
    }
    return parse_primary(p);
}

/* Generic left-folding helper for a binary level. */
static Expr *fold_binary(Parser *p, Expr *(*next)(Parser *),
                         const TokKind *ops, int nops) {
    Expr *left = next(p);
    for (;;) {
        TokKind tt = peek(p)->type;
        int matched = 0;
        for (int i = 0; i < nops; i++) if (tt == ops[i]) { matched = 1; break; }
        if (!matched) break;
        Token *op = advance(p);
        Expr *right = next(p);
        Expr *e = new_expr(EXPR_BINARY, op->line);
        e->as.binary.op = op->type;
        e->as.binary.left = left;
        e->as.binary.right = right;
        left = e;
    }
    return left;
}

static Expr *parse_factor(Parser *p) {
    static const TokKind ops[] = { TOK_STAR, TOK_SLASH };
    return fold_binary(p, parse_unary, ops, 2);
}
static Expr *parse_term(Parser *p) {
    static const TokKind ops[] = { TOK_PLUS, TOK_MINUS };
    return fold_binary(p, parse_factor, ops, 2);
}
static Expr *parse_comparison(Parser *p) {
    static const TokKind ops[] = { TOK_LT, TOK_GT, TOK_LE, TOK_GE };
    return fold_binary(p, parse_term, ops, 4);
}
static Expr *parse_equality(Parser *p) {
    static const TokKind ops[] = { TOK_EQ, TOK_NEQ };
    return fold_binary(p, parse_comparison, ops, 2);
}
static Expr *parse_logic_and(Parser *p) {
    static const TokKind ops[] = { TOK_AND };
    return fold_binary(p, parse_equality, ops, 1);
}
static Expr *parse_logic_or(Parser *p) {
    static const TokKind ops[] = { TOK_OR };
    return fold_binary(p, parse_logic_and, ops, 1);
}
static Expr *parse_expression(Parser *p) { return parse_logic_or(p); }

/* --- statements ------------------------------------------------------ */

/* varDecl = "var" IDENT ":" type "=" expression ";" */
static Stmt *parse_vardecl(Parser *p) {
    Token *kw = advance(p); /* 'var' */
    Token *id = expect(p, TOK_IDENT, "expected variable name");
    expect(p, TOK_COLON, "expected ':' after variable name");
    Type ty = parse_type(p);
    expect(p, TOK_ASSIGN, "expected '=' in var declaration (init required)");
    Expr *init = parse_expression(p);
    expect(p, TOK_SEMI, "expected ';' after var declaration");
    Stmt *s = new_stmt(STMT_VARDECL, kw->line);
    s->as.vardecl.name = id->str_val;
    s->as.vardecl.type = ty;
    s->as.vardecl.init = init;
    return s;
}

/* ifStmt = "if" "(" expr ")" block [ "else" block ] */
static Stmt *parse_if(Parser *p) {
    Token *kw = advance(p); /* 'if' */
    expect(p, TOK_LPAREN, "expected '(' after 'if'");
    Expr *cond = parse_expression(p);
    expect(p, TOK_RPAREN, "expected ')' after if condition");
    Block *then_blk = parse_block(p);
    Block *else_blk = NULL;
    if (match(p, TOK_ELSE)) else_blk = parse_block(p);
    Stmt *s = new_stmt(STMT_IF, kw->line);
    s->as.if_.cond = cond;
    s->as.if_.then_blk = then_blk;
    s->as.if_.else_blk = else_blk;
    return s;
}

/* whileStmt = "while" "(" expr ")" block */
static Stmt *parse_while(Parser *p) {
    Token *kw = advance(p); /* 'while' */
    expect(p, TOK_LPAREN, "expected '(' after 'while'");
    Expr *cond = parse_expression(p);
    expect(p, TOK_RPAREN, "expected ')' after while condition");
    Block *body = parse_block(p);
    Stmt *s = new_stmt(STMT_WHILE, kw->line);
    s->as.while_.cond = cond;
    s->as.while_.body = body;
    return s;
}

/* returnStmt = "return" expression ";" */
static Stmt *parse_return(Parser *p) {
    Token *kw = advance(p); /* 'return' */
    Expr *value = parse_expression(p);
    expect(p, TOK_SEMI, "expected ';' after return value");
    Stmt *s = new_stmt(STMT_RETURN, kw->line);
    s->as.ret = value;
    return s;
}

/* assignStmt vs exprStmt disambiguation via 1-token lookahead (§1.2). */
static Stmt *parse_ident_stmt(Parser *p) {
    /* peek: IDENT followed by '=' => assignment */
    if (peek(p)->type == TOK_IDENT && p->toks[p->pos + 1].type == TOK_ASSIGN) {
        Token *id = advance(p);       /* IDENT */
        advance(p);                   /* '='   */
        Expr *value = parse_expression(p);
        expect(p, TOK_SEMI, "expected ';' after assignment");
        Stmt *s = new_stmt(STMT_ASSIGN, id->line);
        s->as.assign.name = id->str_val;
        s->as.assign.value = value;
        return s;
    }
    /* otherwise an expression statement */
    int line = peek(p)->line;
    Expr *e = parse_expression(p);
    expect(p, TOK_SEMI, "expected ';' after expression");
    Stmt *s = new_stmt(STMT_EXPR, line);
    s->as.expr = e;
    return s;
}

static Stmt *parse_statement(Parser *p) {
    switch (peek(p)->type) {
        case TOK_VAR:    return parse_vardecl(p);
        case TOK_IF:     return parse_if(p);
        case TOK_WHILE:  return parse_while(p);
        case TOK_RETURN: return parse_return(p);
        case TOK_IDENT:  return parse_ident_stmt(p);
        default: {
            /* any other expression statement (literal, '(', unary, ...) */
            int line = peek(p)->line;
            Expr *e = parse_expression(p);
            expect(p, TOK_SEMI, "expected ';' after expression");
            Stmt *s = new_stmt(STMT_EXPR, line);
            s->as.expr = e;
            return s;
        }
    }
}

/* block = "{" { statement } "}" */
static Block *parse_block(Parser *p) {
    expect(p, TOK_LBRACE, "expected '{'");
    Block *b = (Block *)calloc(1, sizeof(Block));
    int cap = 0;
    while (!check(p, TOK_RBRACE) && !check(p, TOK_EOF)) {
        Stmt *s = parse_statement(p);
        if (b->count == cap) {
            cap = cap ? cap * 2 : 8;
            b->stmts = (Stmt **)realloc(b->stmts, (size_t)cap * sizeof(Stmt *));
        }
        b->stmts[b->count++] = s;
    }
    expect(p, TOK_RBRACE, "expected '}'");
    return b;
}

/* funDecl = "fun" IDENT "(" [paramList] ")" ":" type block */
static FunDecl *parse_fundecl(Parser *p) {
    advance(p); /* 'fun' */
    Token *id = expect(p, TOK_IDENT, "expected function name");
    expect(p, TOK_LPAREN, "expected '(' after function name");
    FunDecl *f = (FunDecl *)calloc(1, sizeof(FunDecl));
    f->name = id->str_val;
    int cap = 0;
    if (!check(p, TOK_RPAREN)) {
        do {
            Token *pid = expect(p, TOK_IDENT, "expected parameter name");
            expect(p, TOK_COLON, "expected ':' after parameter name");
            Type ty = parse_type(p);
            if (f->param_count == cap) {
                cap = cap ? cap * 2 : 4;
                f->params = (Param *)realloc(f->params, (size_t)cap * sizeof(Param));
            }
            f->params[f->param_count].name = pid->str_val;
            f->params[f->param_count].type = ty;
            f->param_count++;
        } while (match(p, TOK_COMMA));
    }
    expect(p, TOK_RPAREN, "expected ')' after parameters");
    expect(p, TOK_COLON, "expected ':' before return type");
    f->return_type = parse_type(p);
    f->body = parse_block(p);
    return f;
}

Program *parse(Token *tokens, int count) {
    Parser p;
    p.toks = tokens;
    p.count = count;
    p.pos = 0;

    Program *prog = (Program *)calloc(1, sizeof(Program));
    int cap = 0;
    while (!check(&p, TOK_EOF)) {
        TopLevelItem item;
        if (check(&p, TOK_FUN)) {
            item.kind = ITEM_FUN;
            item.as.fun = parse_fundecl(&p);
        } else {
            item.kind = ITEM_STMT;
            item.as.stmt = parse_statement(&p);
        }
        if (prog->count == cap) {
            cap = cap ? cap * 2 : 16;
            prog->items = (TopLevelItem *)realloc(
                prog->items, (size_t)cap * sizeof(TopLevelItem));
        }
        prog->items[prog->count++] = item;
    }
    return prog;
}

const char *type_name(Type t) {
    switch (t) {
        case TYPE_INT:    return "Int";
        case TYPE_STRING: return "String";
        case TYPE_BOOL:   return "Bool";
    }
    return "?";
}

/* ===================== AST pretty-printer (M2) ======================= */

static void print_indent(int n) { for (int i = 0; i < n; i++) printf("    "); }
static void print_expr(const Expr *e);
static void print_block(const Block *b, int depth);

static void print_expr(const Expr *e) {
    switch (e->kind) {
        case EXPR_INT:    printf("%ld", e->as.int_val); break;
        case EXPR_STRING: printf("\"%s\"", e->as.str_val); break;
        case EXPR_BOOL:   printf("%s", e->as.bool_val ? "true" : "false"); break;
        case EXPR_VAR:    printf("%s", e->as.var_name); break;
        case EXPR_CALL:
            printf("%s(", e->as.call.name);
            for (int i = 0; i < e->as.call.argc; i++) {
                if (i) printf(", ");
                print_expr(e->as.call.args[i]);
            }
            printf(")");
            break;
        case EXPR_UNARY:
            printf("(%s", token_type_name(e->as.unary.op));
            print_expr(e->as.unary.operand);
            printf(")");
            break;
        case EXPR_BINARY:
            printf("(");
            print_expr(e->as.binary.left);
            printf(" %s ", token_type_name(e->as.binary.op));
            print_expr(e->as.binary.right);
            printf(")");
            break;
    }
}

static void print_stmt(const Stmt *s, int depth) {
    print_indent(depth);
    switch (s->kind) {
        case STMT_VARDECL:
            printf("var %s: %s = ", s->as.vardecl.name, type_name(s->as.vardecl.type));
            print_expr(s->as.vardecl.init);
            printf(";\n");
            break;
        case STMT_ASSIGN:
            printf("%s = ", s->as.assign.name);
            print_expr(s->as.assign.value);
            printf(";\n");
            break;
        case STMT_IF:
            printf("if (");
            print_expr(s->as.if_.cond);
            printf(")\n");
            print_block(s->as.if_.then_blk, depth);
            if (s->as.if_.else_blk) {
                print_indent(depth);
                printf("else\n");
                print_block(s->as.if_.else_blk, depth);
            }
            break;
        case STMT_WHILE:
            printf("while (");
            print_expr(s->as.while_.cond);
            printf(")\n");
            print_block(s->as.while_.body, depth);
            break;
        case STMT_RETURN:
            printf("return ");
            print_expr(s->as.ret);
            printf(";\n");
            break;
        case STMT_EXPR:
            print_expr(s->as.expr);
            printf(";\n");
            break;
    }
}

static void print_block(const Block *b, int depth) {
    print_indent(depth);
    printf("{\n");
    for (int i = 0; i < b->count; i++) print_stmt(b->stmts[i], depth + 1);
    print_indent(depth);
    printf("}\n");
}

void ast_print(const Program *prog) {
    for (int i = 0; i < prog->count; i++) {
        const TopLevelItem *it = &prog->items[i];
        if (it->kind == ITEM_FUN) {
            const FunDecl *f = it->as.fun;
            printf("fun %s(", f->name);
            for (int j = 0; j < f->param_count; j++) {
                if (j) printf(", ");
                printf("%s: %s", f->params[j].name, type_name(f->params[j].type));
            }
            printf("): %s\n", type_name(f->return_type));
            print_block(f->body, 0);
        } else {
            print_stmt(it->as.stmt, 0);
        }
    }
}
