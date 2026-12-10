#ifndef OPTIMIZE_H
#define OPTIMIZE_H

#include <string>
#include <vector>

using namespace std;

// basic clean up of three address code: folding, propagation, copies, dead code and jumps
vector<string> optimize(const vector<string>& code);

// copy propagation and common subexpressions inside basic blocks
vector<string> optimizer1(const vector<string>& code);

// jump chaining, branch flipping, unreachable code and dead stores across the function
vector<string> optimizer2(const vector<string>& code);

#endif
