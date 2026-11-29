#include "lexer.h"

struct Pair {
    const char* text;
    const char* type;
};

// keywords from section 2
static const Pair keywords[] = {
    {"int", "INT"},       {"float", "FLOAT"},   {"double", "DOUBLE"}, {"char", "CHAR"},
    {"void", "VOID"},     {"pakka", "PAKKA"},   {"agar", "AGAR"},     {"warna", "WARNA"},
    {"jabtak", "JABTAK"}, {"dohrao", "DOHRAO"}, {"karo", "KARO"},     {"chuno", "CHUNO"},
    {"surat", "SURAT"},   {"baqi", "BAQI"},     {"ruko", "RUKO"},     {"jari", "JARI"},
    {"wapas", "WAPAS"},   {"naap", "NAAP"},     {"dikhao", "DIKHAO"}, {"parho", "PARHO"},
    {"shuru", "SHURU"},   {"khatam", "KHATAM"}, {"aur", "AND"},       {"ya", "OR"},
    {"nahi", "NOT"}
};
static const int keywordCount = sizeof(keywords) / sizeof(keywords[0]);

// these words are only allowed inside comparison phrases
static const char* reservedWords[] = {"barabar", "bara", "chota", "hai"};
static const int reservedCount = sizeof(reservedWords) / sizeof(reservedWords[0]);

struct Phrase {
    const char* words[4];
    int count;
    const char* type;
};

// comparison operators, longest phrases are checked first
static const Phrase phrases[] = {
    {{"chota", "ya", "barabar", "hai"}, 4, "LE"},
    {{"bara", "ya", "barabar", "hai"}, 4, "GE"},
    {{"barabar", "nahi", "hai"}, 3, "NE"},
    {{"chota", "hai"}, 2, "LT"},
    {{"bara", "hai"}, 2, "GT"},
    {{"barabar", "hai"}, 2, "EQ"}
};
static const int phraseCount = sizeof(phrases) / sizeof(phrases[0]);

// two character operators are checked before one character ones
static const Pair twoCharOps[] = {
    {"++", "INC"}, {"--", "DEC"}, {"+=", "PLUS_ASSIGN"}, {"-=", "MINUS_ASSIGN"},
    {"*=", "STAR_ASSIGN"}, {"/=", "SLASH_ASSIGN"}, {"%=", "MOD_ASSIGN"}
};
static const int twoCharCount = sizeof(twoCharOps) / sizeof(twoCharOps[0]);

static const Pair oneCharOps[] = {
    {"+", "PLUS"}, {"-", "MINUS"}, {"*", "STAR"}, {"/", "SLASH"}, {"%", "MOD"},
    {"=", "ASSIGN"}, {"(", "LP"}, {")", "RP"}, {"[", "LB"}, {"]", "RB"},
    {";", "SEMI"}, {",", "COMMA"}, {":", "COLON"}
};
static const int oneCharCount = sizeof(oneCharOps) / sizeof(oneCharOps[0]);

// current lexer state
static string src;
static int pos;
static int line;
static int col;
static vector<Token> tokenList;
static vector<string> errorList;

static bool isLetter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

static bool isSpace(char c) {
    return c == ' ' || c == '\t' || c == '\n';
}

static bool isPrintable(char c) {
    return c >= 32 && c <= 126;
}

static bool isEscape(char c) {
    return c == 'n' || c == 't' || c == '\\' || c == '\'' || c == '"' || c == '0';
}

static bool atEnd() {
    return pos >= (int)src.size();
}

static char peek(int ahead) {
    if (pos + ahead < (int)src.size()) return src[pos + ahead];
    return '\0';
}

static void advance() {
    if (src[pos] == '\n') {
        line++;
        col = 1;
    } else {
        col++;
    }
    pos++;
}

// skips one bad character, a non ascii character can take more than one byte
static void skipBadChar() {
    advance();
    while (!atEnd() && (unsigned char)src[pos] >= 0x80 && (unsigned char)src[pos] <= 0xBF) advance();
}

static void addToken(const string& type, const string& lexeme, int l, int c) {
    Token t;
    t.type = type;
    t.lexeme = lexeme;
    t.line = l;
    t.col = c;
    tokenList.push_back(t);
}

static void addError(int l, int c, const string& msg) {
    errorList.push_back("Lexical error at line " + to_string(l) + ", column " + to_string(c) + ": " + msg);
}

static string charText(char c) {
    if (isPrintable(c)) return string("'") + c + "'";
    return "(code " + to_string((unsigned char)c) + ")";
}

// CRLF and CR are changed to a normal newline
static string fixNewlines(const string& text) {
    string out;
    for (int i = 0; i < (int)text.size(); i++) {
        if (text[i] == '\r') {
            out += '\n';
            if (i + 1 < (int)text.size() && text[i + 1] == '\n') i++;
        } else {
            out += text[i];
        }
    }
    return out;
}

static string findKeyword(const string& word) {
    for (int i = 0; i < keywordCount; i++) {
        if (word == keywords[i].text) return keywords[i].type;
    }
    return "";
}

static bool isReserved(const string& word) {
    for (int i = 0; i < reservedCount; i++) {
        if (word == reservedWords[i]) return true;
    }
    return false;
}

// returns the identifier shaped word that starts at index p
static string wordAt(int p) {
    int q = p;
    while (q < (int)src.size() && (isLetter(src[q]) || isDigit(src[q]))) q++;
    return src.substr(p, q - p);
}

// tries every phrase at index p, returns the end index or -1
static int matchPhrase(int p, string& type) {
    for (int i = 0; i < phraseCount; i++) {
        int q = p;
        bool ok = true;
        for (int w = 0; w < phrases[i].count && ok; w++) {
            if (w > 0) {
                // words need at least one space, tab or newline between them
                int before = q;
                while (q < (int)src.size() && isSpace(src[q])) q++;
                if (q == before) ok = false;
            }
            string word = wordAt(q);
            if (ok && word == phrases[i].words[w]) q += word.size();
            else ok = false;
        }
        if (ok) {
            type = phrases[i].type;
            return q;
        }
    }
    return -1;
}

static void readWord() {
    int startLine = line, startCol = col, start = pos;

    // comparison phrases are checked before single words
    string type;
    int end = matchPhrase(pos, type);
    if (end != -1) {
        while (pos < end) advance();
        addToken(type, src.substr(start, end - start), startLine, startCol);
        return;
    }

    string word = wordAt(pos);
    for (int i = 0; i < (int)word.size(); i++) advance();

    string keyword = findKeyword(word);
    if (keyword != "") addToken(keyword, word, startLine, startCol);
    else if (isReserved(word)) addError(startLine, startCol, "'" + word + "' is reserved and can only be used in a comparison phrase");
    else addToken("ID", word, startLine, startCol);
}

static void readNumber() {
    int startLine = line, startCol = col, start = pos;
    string type = "INT_LIT";
    while (!atEnd() && isDigit(src[pos])) advance();

    // a float needs digits on both sides of the dot
    if (!atEnd() && src[pos] == '.' && isDigit(peek(1))) {
        type = "FLOAT_LIT";
        advance();
        while (!atEnd() && isDigit(src[pos])) advance();
    }
    addToken(type, src.substr(start, pos - start), startLine, startCol);
}

static void readCharLit() {
    int startLine = line, startCol = col, start = pos;
    bool ok = true;
    advance();

    if (atEnd() || src[pos] == '\n') {
        addError(startLine, startCol, "unterminated character literal");
        return;
    }
    if (src[pos] == '\'') {
        advance();
        addError(startLine, startCol, "empty character literal");
        return;
    }

    if (src[pos] == '\\') {
        if (!isEscape(peek(1))) {
            addError(line, col, "invalid escape sequence '\\" + string(1, peek(1)) + "'");
            ok = false;
        }
        advance();
        if (!atEnd() && src[pos] != '\n') advance();
    } else if (isPrintable(src[pos])) {
        advance();
    } else {
        addError(line, col, "invalid character " + charText(src[pos]) + " in character literal");
        ok = false;
        skipBadChar();
    }

    if (!atEnd() && src[pos] == '\'') {
        advance();
        if (ok) addToken("CHAR_LIT", src.substr(start, pos - start), startLine, startCol);
        return;
    }

    // there is more than one character, so look for the closing quote on this line
    while (!atEnd() && src[pos] != '\n' && src[pos] != '\'') advance();
    if (!atEnd() && src[pos] == '\'') {
        advance();
        addError(startLine, startCol, "malformed character literal (only one character allowed)");
    } else {
        addError(startLine, startCol, "unterminated character literal");
    }
}

static void readString() {
    int startLine = line, startCol = col, start = pos;
    bool ok = true;
    advance();

    while (true) {
        if (atEnd() || src[pos] == '\n') {
            addError(startLine, startCol, "unterminated string literal");
            return;
        }
        char c = src[pos];
        if (c == '"') {
            advance();
            break;
        }
        if (c == '\\') {
            if (!isEscape(peek(1))) {
                addError(line, col, "invalid escape sequence '\\" + string(1, peek(1)) + "'");
                ok = false;
            }
            advance();
            if (!atEnd() && src[pos] != '\n') advance();
        } else if (isPrintable(c)) {
            advance();
        } else {
            addError(line, col, "invalid character " + charText(c) + " in string literal");
            ok = false;
            skipBadChar();
        }
    }

    if (ok) addToken("STRING_LIT", src.substr(start, pos - start), startLine, startCol);
}

static void skipLineComment() {
    while (!atEnd() && src[pos] != '\n') advance();
}

static void skipBlockComment() {
    int startLine = line, startCol = col;
    advance();
    advance();
    while (!atEnd()) {
        if (src[pos] == '*' && peek(1) == '/') {
            advance();
            advance();
            return;
        }
        advance();
    }
    addError(startLine, startCol, "unterminated block comment");
}

static bool readOperator() {
    int startLine = line, startCol = col;

    for (int i = 0; i < twoCharCount; i++) {
        if (src[pos] == twoCharOps[i].text[0] && peek(1) == twoCharOps[i].text[1]) {
            advance();
            advance();
            addToken(twoCharOps[i].type, twoCharOps[i].text, startLine, startCol);
            return true;
        }
    }
    for (int i = 0; i < oneCharCount; i++) {
        if (src[pos] == oneCharOps[i].text[0]) {
            advance();
            addToken(oneCharOps[i].type, oneCharOps[i].text, startLine, startCol);
            return true;
        }
    }
    return false;
}

void runLexer(const string& text, vector<Token>& tokens, vector<string>& errors) {
    src = fixNewlines(text);
    pos = 0;
    line = 1;
    col = 1;
    tokenList.clear();
    errorList.clear();

    while (!atEnd()) {
        char c = src[pos];
        if (isSpace(c)) advance();
        else if (c == '/' && peek(1) == '/') skipLineComment();
        else if (c == '/' && peek(1) == '*') skipBlockComment();
        else if (isLetter(c)) readWord();
        else if (isDigit(c)) readNumber();
        else if (c == '\'') readCharLit();
        else if (c == '"') readString();
        else if (!readOperator()) {
            addError(line, col, "invalid character " + charText(c));
            skipBadChar();
        }
    }

    addToken("EOF", "$", line, col);
    tokens = tokenList;
    errors = errorList;
}

string showLexeme(const string& lexeme) {
    string out;
    for (int i = 0; i < (int)lexeme.size(); i++) {
        if (lexeme[i] == '\n') out += "\\n";
        else out += lexeme[i];
    }
    return out;
}
