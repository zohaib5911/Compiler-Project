#ifndef PARSER_H
#define PARSER_H

#include <ostream>
#include <string>
#include <vector>
#include "lexer.h"

// computes FIRST, FOLLOW and the LL(1) table from the hardcoded grammar
void buildParser();

void printGrammarInfo(ostream& out);
void printFirstFollow(ostream& out);
void printParseTable(ostream& out);

// runs the table driven parser and writes the trace, returns true if accepted
bool parseTokens(const vector<Token>& tokens, ostream& trace, string& error);

#endif
