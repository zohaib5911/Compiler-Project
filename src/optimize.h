#ifndef OPTIMIZE_H
#define OPTIMIZE_H

#include <string>
#include <vector>

using namespace std;

// basic clean up of three address code: folding, propagation, copies, dead code and jumps
vector<string> optimize(const vector<string>& code);

#endif
