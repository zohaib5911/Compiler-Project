#include <fstream>
#include <iostream>
#include <sstream>
#include "lexer.h"
#include "parser.h"

using namespace std;

// usage: ./c2 program.c2
// writes tokens.txt, first_follow.txt, parse_table.txt and trace.txt in the current folder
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
    bool ok = parseTokens(tokens, traceFile, error);
    traceFile.close();

    if (!ok) {
        cout << error << endl;
        cout << "Parser: input rejected, see trace.txt" << endl;
        return 3;
    }
    cout << "Parser: input accepted, see trace.txt" << endl;
    return 0;
}
