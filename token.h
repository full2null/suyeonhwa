/* token.h — token kinds produced by the lexer for language L.
 *
 * The lexer turns raw source text into a flat array of Token values.
 * A token carries its kind plus any payload (integer value for INT,
 * the string body for STRING/IDENT) and a source line for error messages. */
#ifndef TOKEN_H
#define TOKEN_H

typedef enum {
    /* literals / identifiers */
    TOK_INT,     /* integer literal, value in .int_val            */
    TOK_STRING,  /* string literal (no escapes), body in .str_val */
    TOK_IDENT,   /* identifier, name in .str_val                  */

    /* keywords */
    TOK_VAR,
    TOK_FUN,
    TOK_IF,
    TOK_ELSE,
    TOK_WHILE,
    TOK_RETURN,
    TOK_TRUE,
    TOK_FALSE,
    TOK_TYPE_INT,     /* Int    */
    TOK_TYPE_STRING,  /* String */
    TOK_TYPE_BOOL,    /* Bool   */

    /* punctuation */
    TOK_LPAREN,   /* ( */
    TOK_RPAREN,   /* ) */
    TOK_LBRACE,   /* { */
    TOK_RBRACE,   /* } */
    TOK_COMMA,    /* , */
    TOK_COLON,    /* : */
    TOK_SEMI,     /* ; */

    /* operators */
    TOK_ASSIGN,   /* =  */
    TOK_PLUS,     /* +  */
    TOK_MINUS,    /* -  */
    TOK_STAR,     /* *  */
    TOK_SLASH,    /* /  */
    TOK_BANG,     /* !  */
    TOK_EQ,       /* == */
    TOK_NEQ,      /* != */
    TOK_LT,       /* <  */
    TOK_GT,       /* >  */
    TOK_LE,       /* <= */
    TOK_GE,       /* >= */
    TOK_AND,      /* && */
    TOK_OR,       /* || */

    TOK_EOF       /* end of input */
} TokKind;

typedef struct {
    TokKind type;
    long      int_val;  /* valid when type == TOK_INT               */
    char     *str_val;  /* valid when type == TOK_STRING/TOK_IDENT  */
    int       line;     /* 1-based source line, for error messages  */
} Token;

/* Human-readable token name, used by the token dumper and error paths. */
const char *token_type_name(TokKind t);

#endif /* TOKEN_H */
