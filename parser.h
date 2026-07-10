/* parser.h — token stream -> AST, following the §1.1 grammar. */
#ifndef PARSER_H
#define PARSER_H

#include "ast.h"
#include "token.h"

/* Parse a full program from the token array (terminated by TOK_EOF).
 * On a syntax error, prints to stderr and exits the process (§6). */
Program *parse(Token *tokens, int count);

/* Re-print the AST as L-like source (M2 round-trip verification).
 * Fully parenthesizes expressions so precedence/associativity is visible. */
void ast_print(const Program *prog);

#endif /* PARSER_H */
