/* evaluator.h — tree-walking execution of the AST (§2). */
#ifndef EVALUATOR_H
#define EVALUATOR_H

#include "ast.h"
#include "environment.h"

/* Run a whole program using the chosen environment backend.
 * Registers all top-level functions, then executes top-level statements in
 * order. Function calls ride the C recursion stack (§2, §11): no explicit
 * call stack is built. */
void run_program(Program *prog, const EnvOps *ops);

#endif /* EVALUATOR_H */
