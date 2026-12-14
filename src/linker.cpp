#include "linker.h"
#include <cstdlib>

bool runLinker(const string& compiler) {
    string folder = compiler.find('/') == string::npos ? "." : compiler.substr(0, compiler.rfind('/'));
    string command = "cc program.o \"" + folder + "/runtime.o\" -o program";
    return system(command.c_str()) == 0;
}
