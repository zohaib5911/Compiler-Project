#ifndef CODEGEN_H
#define CODEGEN_H

#include <string>
#include <vector>
#include "lexer.h"
#include "parser.h"

// three address code for a program that passed the semantic checks, instructions are indented
vector<string> runCodegen(const vector<Node>& parseTree, const vector<Token>& tokens);

#endif
