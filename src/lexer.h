#ifndef LEXER_H
#define LEXER_H

#include <string>
#include <vector>

using namespace std;

struct Token {
    string type;
    string lexeme;
    int line;
    int col;
};

// splits the source text into tokens, the last token is always EOF
void runLexer(const string& text, vector<Token>& tokens, vector<string>& errors);

// shows newlines inside a lexeme as \n
string showLexeme(const string& lexeme);

#endif
