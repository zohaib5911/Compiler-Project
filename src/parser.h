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

struct Node {
    string symbol;
    int token;
    vector<int> kids;
};

// runs the table driven parser, writes the trace and builds the parse tree (root is tree[0])
bool parseTokens(const vector<Token>& tokens, ostream& trace, string& error, vector<Node>& tree);

#endif
