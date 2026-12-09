#ifndef CODEGEN_H
#define CODEGEN_H

#include <ostream>
#include <vector>
#include "lexer.h"
#include "parser.h"

// writes three address code for a program that passed the semantic checks, returns the instruction count
int runCodegen(const vector<Node>& parseTree, const vector<Token>& tokens, ostream& out);

#endif
