#include <fstream>
#include <iostream>
#include <sstream>
#include "lexer.h"
#include "parser.h"
#include "semantic.h"
#include "codegen.h"
#include "optimize.h"
#include "exegen.h"
#include "linker.h"

using namespace std;

// writes the code lines to a file and returns how many are instructions
static int writeCode(const string& name, const vector<string>& code) {
    ofstream out(name);
    int count = 0;
    for (int i = 0; i < (int)code.size(); i++) {
        out << code[i] << endl;
        if (code[i].compare(0, 4, "    ") == 0) count++;
    }
    return count;
}

// usage: ./c2 program.c2
// writes tokens.txt, first_follow.txt, parse_table.txt, trace.txt, symbols.txt, tac.txt, tac_opt.txt, opt1.txt, opt2.txt, program.c, program.o and the executable program in the current folder
int main(int argc, char* argv[]) {
    if (argc != 2) {
        cout << "Usage: " << argv[0] << " <file.c2>" << endl;
        return 1;
    }

    ifstream in(argv[1], ios::binary);
    if (!in) {
        cout << "Cannot open file: " << argv[1] << endl;
        return 1;
    }
    stringstream buffer;
    buffer << in.rdbuf();

    // lexer
    vector<Token> tokens;
    vector<string> errors;
    runLexer(buffer.str(), tokens, errors);

    ofstream tokenFile("tokens.txt");
    for (int i = 0; i < (int)tokens.size(); i++) {
        tokenFile << showLexeme(tokens[i].lexeme) << " = " << tokens[i].type << endl;
    }
    tokenFile.close();
    cout << "Lexer: " << tokens.size() << " tokens written to tokens.txt" << endl;

    if (!errors.empty()) {
        for (int i = 0; i < (int)errors.size(); i++) cout << errors[i] << endl;
        cout << "Parsing skipped because of lexical errors." << endl;
        return 2;
    }

    // parser
    buildParser();
    printGrammarInfo(cout);

    ofstream setsFile("first_follow.txt");
    printFirstFollow(setsFile);
    setsFile.close();

    ofstream tableFile("parse_table.txt");
    printParseTable(tableFile);
    tableFile.close();

    ofstream traceFile("trace.txt");
    string error;
    vector<Node> tree;
    bool ok = parseTokens(tokens, traceFile, error, tree);
    traceFile.close();

    if (!ok) {
        cout << error << endl;
        cout << "Parser: input rejected, see trace.txt" << endl;
        return 3;
    }
    cout << "Parser: input accepted, see trace.txt" << endl;

    // semantic analyzer
    vector<string> semErrors;
    bool valid = runSemantic(tree, tokens, semErrors);
    ofstream symbolFile("symbols.txt");
    printSymbols(symbolFile);
    symbolFile.close();

    if (!valid) {
        for (int i = 0; i < (int)semErrors.size(); i++) cout << semErrors[i] << endl;
        cout << "Semantic analyzer: " << semErrors.size() << " error(s), see symbols.txt" << endl;
        return 4;
    }
    cout << "Semantic analyzer: no errors, see symbols.txt" << endl;

    // intermediate code
    vector<string> tac = runCodegen(tree, tokens);
    cout << "Code generator: " << writeCode("tac.txt", tac) << " instructions written to tac.txt" << endl;
    vector<string> opt = optimize(tac);
    cout << "Optimizer: " << writeCode("tac_opt.txt", opt) << " instructions written to tac_opt.txt" << endl;
    vector<string> opt1 = optimizer1(opt);
    cout << "Optimizer 1: " << writeCode("opt1.txt", opt1) << " instructions written to opt1.txt" << endl;
    vector<string> opt2 = optimizer2(opt1);
    cout << "Optimizer 2: " << writeCode("opt2.txt", opt2) << " instructions written to opt2.txt" << endl;

    // executable
    writeCode("program.c", runExegen(opt2, codeTypes()));
    if (!buildObject()) {
        cout << "Exe generator: could not compile program.c" << endl;
        return 5;
    }
    cout << "Exe generator: program.c compiled to program.o" << endl;
    if (!runLinker(argv[0])) {
        cout << "Linker: could not link program.o with runtime.o" << endl;
        return 5;
    }
    cout << "Linker: program.o and runtime.o linked into program" << endl;
    return 0;
}
