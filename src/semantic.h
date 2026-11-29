#ifndef SEMANTIC_H
#define SEMANTIC_H

#include <ostream>
#include <string>
#include <vector>
#include "lexer.h"
#include "parser.h"

// checks the rules of section 7 on the parse tree, returns true if there are no errors
bool runSemantic(const vector<Node>& parseTree, const vector<Token>& tokens, vector<string>& errors);

void printSymbols(ostream& out);

#endif
