#ifndef CODEGEN_H
#define CODEGEN_H

#include <map>
#include <string>
#include <vector>
#include "lexer.h"
#include "parser.h"

// three address code for a program that passed the semantic checks, instructions are indented
vector<string> runCodegen(const vector<Node>& parseTree, const vector<Token>& tokens);

// type of every name in the code as types[function][name], globals and functions are under ""
// arrays look like int[6], array parameters like int[] and functions like int()
map<string, map<string, string> > codeTypes();

#endif
