#ifndef EXEGEN_H
#define EXEGEN_H

#include <map>
#include <string>
#include <vector>

using namespace std;

// turns three address code into C, one line for each instruction
vector<string> runExegen(const vector<string>& code, const map<string, map<string, string> >& nameTypes);

// compiles program.c into the object file program.o
bool buildObject();

#endif
