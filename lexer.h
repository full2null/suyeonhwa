/* lexer.h — string -> token stream for language L. */
#ifndef LEXER_H
#define LEXER_H

#include "token.h"

/* Tokenize the whole NUL-terminated source buffer.
 * Returns a heap array of tokens terminated by a TOK_EOF token, and writes
 * the token count (including the EOF token) to *out_count.
 * On a lexical error, prints to stderr and exits the process (§6 policy). */
Token *lex(const char *src, int *out_count);

/* Print all tokens to stdout, one per line (M1 verification aid). */
void lex_dump(const Token *tokens, int count);

#endif /* LEXER_H */
