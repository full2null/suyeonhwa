/* lexer.c — hand-written scanner for language L.
 *
 * Skips whitespace and `// line` comments, recognizes keywords/idents,
 * integer and string literals, and all operators/punctuation. Errors
 * (unterminated string, stray character) print to stderr and exit. */
#include "lexer.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* --- scanner state --------------------------------------------------- */
typedef struct {
    const char *src;
    size_t      pos;
    int         line;
    Token      *toks;
    int         count;
    int         cap;
} Lexer;

static void lex_error(const Lexer *lx, const char *msg) {
    fprintf(stderr, "Lex error (line %d): %s\n", lx->line, msg);
    exit(1);
}

static void push(Lexer *lx, Token t) {
    if (lx->count == lx->cap) {
        lx->cap = lx->cap ? lx->cap * 2 : 64;
        lx->toks = (Token *)realloc(lx->toks, (size_t)lx->cap * sizeof(Token));
        if (!lx->toks) { fprintf(stderr, "out of memory\n"); exit(1); }
    }
    lx->toks[lx->count++] = t;
}

static Token mk(TokKind type, int line) {
    Token t;
    t.type = type;
    t.int_val = 0;
    t.str_val = NULL;
    t.line = line;
    return t;
}

static char peek(const Lexer *lx)  { return lx->src[lx->pos]; }
static char peek2(const Lexer *lx) { return lx->src[lx->pos] ? lx->src[lx->pos + 1] : '\0'; }

static char advance(Lexer *lx) {
    char c = lx->src[lx->pos++];
    if (c == '\n') lx->line++;
    return c;
}

/* Keyword table: maps reserved words to their token kinds. */
static TokKind keyword_kind(const char *s) {
    if (strcmp(s, "var") == 0)    return TOK_VAR;
    if (strcmp(s, "fun") == 0)    return TOK_FUN;
    if (strcmp(s, "if") == 0)     return TOK_IF;
    if (strcmp(s, "else") == 0)   return TOK_ELSE;
    if (strcmp(s, "while") == 0)  return TOK_WHILE;
    if (strcmp(s, "return") == 0) return TOK_RETURN;
    if (strcmp(s, "true") == 0)   return TOK_TRUE;
    if (strcmp(s, "false") == 0)  return TOK_FALSE;
    if (strcmp(s, "Int") == 0)    return TOK_TYPE_INT;
    if (strcmp(s, "String") == 0) return TOK_TYPE_STRING;
    if (strcmp(s, "Bool") == 0)   return TOK_TYPE_BOOL;
    return TOK_IDENT;
}

static void skip_trivia(Lexer *lx) {
    for (;;) {
        char c = peek(lx);
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            advance(lx);
        } else if (c == '/' && peek2(lx) == '/') {
            /* line comment: consume to end of line */
            while (peek(lx) && peek(lx) != '\n') advance(lx);
        } else {
            return;
        }
    }
}

static void scan_number(Lexer *lx) {
    int line = lx->line;
    size_t start = lx->pos;
    while (isdigit((unsigned char)peek(lx))) advance(lx);
    size_t len = lx->pos - start;
    char *buf = (char *)malloc(len + 1);
    memcpy(buf, lx->src + start, len);
    buf[len] = '\0';
    Token t = mk(TOK_INT, line);
    t.int_val = strtol(buf, NULL, 10);
    free(buf);
    push(lx, t);
}

static void scan_string(Lexer *lx) {
    int line = lx->line;
    advance(lx); /* opening quote */
    size_t start = lx->pos;
    while (peek(lx) && peek(lx) != '"') {
        if (peek(lx) == '\n') lex_error(lx, "newline inside string literal");
        advance(lx);
    }
    if (peek(lx) != '"') lex_error(lx, "unterminated string literal");
    size_t len = lx->pos - start;
    char *buf = (char *)malloc(len + 1);
    memcpy(buf, lx->src + start, len);
    buf[len] = '\0';
    advance(lx); /* closing quote */
    Token t = mk(TOK_STRING, line);
    t.str_val = buf;
    push(lx, t);
}

static void scan_ident(Lexer *lx) {
    int line = lx->line;
    size_t start = lx->pos;
    while (isalnum((unsigned char)peek(lx)) || peek(lx) == '_') advance(lx);
    size_t len = lx->pos - start;
    char *buf = (char *)malloc(len + 1);
    memcpy(buf, lx->src + start, len);
    buf[len] = '\0';
    TokKind kind = keyword_kind(buf);
    Token t = mk(kind, line);
    if (kind == TOK_IDENT) t.str_val = buf; else free(buf);
    push(lx, t);
}

Token *lex(const char *src, int *out_count) {
    Lexer lx;
    lx.src = src;
    lx.pos = 0;
    lx.line = 1;
    lx.toks = NULL;
    lx.count = 0;
    lx.cap = 0;

    for (;;) {
        skip_trivia(&lx);
        char c = peek(&lx);
        if (c == '\0') break;
        int line = lx.line;

        if (isdigit((unsigned char)c)) { scan_number(&lx); continue; }
        if (c == '"')                  { scan_string(&lx); continue; }
        if (isalpha((unsigned char)c) || c == '_') { scan_ident(&lx); continue; }

        /* single- and two-character operators / punctuation */
        switch (c) {
            case '(': advance(&lx); push(&lx, mk(TOK_LPAREN, line)); break;
            case ')': advance(&lx); push(&lx, mk(TOK_RPAREN, line)); break;
            case '{': advance(&lx); push(&lx, mk(TOK_LBRACE, line)); break;
            case '}': advance(&lx); push(&lx, mk(TOK_RBRACE, line)); break;
            case ',': advance(&lx); push(&lx, mk(TOK_COMMA, line)); break;
            case ':': advance(&lx); push(&lx, mk(TOK_COLON, line)); break;
            case ';': advance(&lx); push(&lx, mk(TOK_SEMI, line)); break;
            case '+': advance(&lx); push(&lx, mk(TOK_PLUS, line)); break;
            case '-': advance(&lx); push(&lx, mk(TOK_MINUS, line)); break;
            case '*': advance(&lx); push(&lx, mk(TOK_STAR, line)); break;
            case '/': advance(&lx); push(&lx, mk(TOK_SLASH, line)); break;
            case '=':
                advance(&lx);
                if (peek(&lx) == '=') { advance(&lx); push(&lx, mk(TOK_EQ, line)); }
                else                  { push(&lx, mk(TOK_ASSIGN, line)); }
                break;
            case '!':
                advance(&lx);
                if (peek(&lx) == '=') { advance(&lx); push(&lx, mk(TOK_NEQ, line)); }
                else                  { push(&lx, mk(TOK_BANG, line)); }
                break;
            case '<':
                advance(&lx);
                if (peek(&lx) == '=') { advance(&lx); push(&lx, mk(TOK_LE, line)); }
                else                  { push(&lx, mk(TOK_LT, line)); }
                break;
            case '>':
                advance(&lx);
                if (peek(&lx) == '=') { advance(&lx); push(&lx, mk(TOK_GE, line)); }
                else                  { push(&lx, mk(TOK_GT, line)); }
                break;
            case '&':
                advance(&lx);
                if (peek(&lx) == '&') { advance(&lx); push(&lx, mk(TOK_AND, line)); }
                else lex_error(&lx, "expected '&&'");
                break;
            case '|':
                advance(&lx);
                if (peek(&lx) == '|') { advance(&lx); push(&lx, mk(TOK_OR, line)); }
                else lex_error(&lx, "expected '||'");
                break;
            default:
                lex_error(&lx, "unexpected character");
        }
    }

    push(&lx, mk(TOK_EOF, lx.line));
    *out_count = lx.count;
    return lx.toks;
}

const char *token_type_name(TokKind t) {
    switch (t) {
        case TOK_INT: return "INT";
        case TOK_STRING: return "STRING";
        case TOK_IDENT: return "IDENT";
        case TOK_VAR: return "var";
        case TOK_FUN: return "fun";
        case TOK_IF: return "if";
        case TOK_ELSE: return "else";
        case TOK_WHILE: return "while";
        case TOK_RETURN: return "return";
        case TOK_TRUE: return "true";
        case TOK_FALSE: return "false";
        case TOK_TYPE_INT: return "Int";
        case TOK_TYPE_STRING: return "String";
        case TOK_TYPE_BOOL: return "Bool";
        case TOK_LPAREN: return "(";
        case TOK_RPAREN: return ")";
        case TOK_LBRACE: return "{";
        case TOK_RBRACE: return "}";
        case TOK_COMMA: return ",";
        case TOK_COLON: return ":";
        case TOK_SEMI: return ";";
        case TOK_ASSIGN: return "=";
        case TOK_PLUS: return "+";
        case TOK_MINUS: return "-";
        case TOK_STAR: return "*";
        case TOK_SLASH: return "/";
        case TOK_BANG: return "!";
        case TOK_EQ: return "==";
        case TOK_NEQ: return "!=";
        case TOK_LT: return "<";
        case TOK_GT: return ">";
        case TOK_LE: return "<=";
        case TOK_GE: return ">=";
        case TOK_AND: return "&&";
        case TOK_OR: return "||";
        case TOK_EOF: return "EOF";
    }
    return "?";
}

void lex_dump(const Token *tokens, int count) {
    for (int i = 0; i < count; i++) {
        const Token *t = &tokens[i];
        printf("%3d  %-8s", t->line, token_type_name(t->type));
        if (t->type == TOK_INT)         printf("  %ld", t->int_val);
        else if (t->type == TOK_STRING) printf("  \"%s\"", t->str_val);
        else if (t->type == TOK_IDENT)  printf("  %s", t->str_val);
        printf("\n");
    }
}
