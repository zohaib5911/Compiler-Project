#ifndef LINKER_H
#define LINKER_H

#include <string>

using namespace std;

// links program.o with runtime.o from the compiler's folder into the executable program
bool runLinker(const string& compiler);

#endif
