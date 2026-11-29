#include "parser.h"
#include <map>
#include <set>
#include <sstream>

// numbered productions from section 5, production number = position in this list
// uppercase names are terminals, lowercase names are non-terminals
static const char* grammar[][2] = {
    {"program",        "ext_list EOF"},                                          // 001
    {"ext_list",       "ext_decl ext_list"},                                     // 002
    {"ext_list",       "EPSILON"},                                               // 003
    {"ext_decl",       "PAKKA type_spec init_decl_list SEMI"},                   // 004
    {"ext_decl",       "type_spec ID ext_tail"},                                 // 005
    {"ext_tail",       "LP param_list RP func_end"},                             // 006
    {"ext_tail",       "array_dims init_opt init_decl_more SEMI"},               // 007
    {"func_end",       "block"},                                                 // 008
    {"func_end",       "SEMI"},                                                  // 009
    {"param_list",     "param param_more"},                                      // 010
    {"param_list",     "EPSILON"},                                               // 011
    {"param_more",     "COMMA param param_more"},                                // 012
    {"param_more",     "EPSILON"},                                               // 013
    {"param",          "type_spec ID param_array"},                              // 014
    {"param_array",    "LB RB"},                                                 // 015
    {"param_array",    "EPSILON"},                                               // 016
    {"type_spec",      "INT"},                                                   // 017
    {"type_spec",      "FLOAT"},                                                 // 018
    {"type_spec",      "DOUBLE"},                                                // 019
    {"type_spec",      "CHAR"},                                                  // 020
    {"type_spec",      "VOID"},                                                  // 021
    {"var_decl",       "decl_core SEMI"},                                        // 022
    {"decl_core",      "const_opt type_spec init_decl_list"},                    // 023
    {"const_opt",      "PAKKA"},                                                 // 024
    {"const_opt",      "EPSILON"},                                               // 025
    {"init_decl_list", "init_decl init_decl_more"},                              // 026
    {"init_decl_more", "COMMA init_decl init_decl_more"},                        // 027
    {"init_decl_more", "EPSILON"},                                               // 028
    {"init_decl",      "ID array_dims init_opt"},                                // 029
    {"array_dims",     "LB INT_LIT RB array_dims"},                              // 030
    {"array_dims",     "EPSILON"},                                               // 031
    {"init_opt",       "ASSIGN initializer"},                                    // 032
    {"init_opt",       "EPSILON"},                                               // 033
    {"initializer",    "expr"},                                                  // 034
    {"initializer",    "SHURU init_list KHATAM"},                                // 035
    {"init_list",      "initializer init_more"},                                 // 036
    {"init_more",      "COMMA initializer init_more"},                           // 037
    {"init_more",      "EPSILON"},                                               // 038
    {"block",          "SHURU block_items KHATAM"},                              // 039
    {"block_items",    "block_item block_items"},                                // 040
    {"block_items",    "EPSILON"},                                               // 041
    {"block_item",     "var_decl"},                                              // 042
    {"block_item",     "stmt"},                                                  // 043
    {"stmt",           "block"},                                                 // 044
    {"stmt",           "expr_stmt"},                                             // 045
    {"stmt",           "agar_stmt"},                                             // 046
    {"stmt",           "jabtak_stmt"},                                           // 047
    {"stmt",           "karo_stmt"},                                             // 048
    {"stmt",           "dohrao_stmt"},                                           // 049
    {"stmt",           "chuno_stmt"},                                            // 050
    {"stmt",           "ruko_stmt"},                                             // 051
    {"stmt",           "jari_stmt"},                                             // 052
    {"stmt",           "wapas_stmt"},                                            // 053
    {"stmt",           "dikhao_stmt"},                                           // 054
    {"stmt",           "parho_stmt"},                                            // 055
    {"expr_stmt",      "expr SEMI"},                                             // 056
    {"expr_stmt",      "SEMI"},                                                  // 057
    {"agar_stmt",      "AGAR LP expr RP stmt else_part"},                        // 058
    {"else_part",      "WARNA stmt"},                                            // 059
    {"else_part",      "EPSILON"},                                               // 060
    {"jabtak_stmt",    "JABTAK LP expr RP stmt"},                                // 061
    {"karo_stmt",      "KARO stmt JABTAK LP expr RP SEMI"},                      // 062
    {"dohrao_stmt",    "DOHRAO LP for_init SEMI opt_expr SEMI opt_expr RP stmt"}, // 063
    {"for_init",       "decl_core"},                                             // 064
    {"for_init",       "expr"},                                                  // 065
    {"for_init",       "EPSILON"},                                               // 066
    {"opt_expr",       "expr"},                                                  // 067
    {"opt_expr",       "EPSILON"},                                               // 068
    {"chuno_stmt",     "CHUNO LP expr RP SHURU case_list KHATAM"},               // 069
    {"case_list",      "case_clause case_list"},                                 // 070
    {"case_list",      "EPSILON"},                                               // 071
    {"case_clause",    "SURAT case_label COLON stmt_list"},                      // 072
    {"case_clause",    "BAQI COLON stmt_list"},                                  // 073
    {"case_label",     "INT_LIT"},                                               // 074
    {"case_label",     "MINUS INT_LIT"},                                         // 075
    {"case_label",     "CHAR_LIT"},                                              // 076
    {"stmt_list",      "stmt stmt_list"},                                        // 077
    {"stmt_list",      "EPSILON"},                                               // 078
    {"ruko_stmt",      "RUKO SEMI"},                                             // 079
    {"jari_stmt",      "JARI SEMI"},                                             // 080
    {"wapas_stmt",     "WAPAS ret_tail"},                                        // 081
    {"ret_tail",       "expr SEMI"},                                             // 082
    {"ret_tail",       "SEMI"},                                                  // 083
    {"dikhao_stmt",    "DIKHAO LP arg_list RP SEMI"},                            // 084
    {"parho_stmt",     "PARHO LP lvalue_list RP SEMI"},                          // 085
    {"lvalue_list",    "lvalue lvalue_more"},                                    // 086
    {"lvalue_more",    "COMMA lvalue lvalue_more"},                              // 087
    {"lvalue_more",    "EPSILON"},                                               // 088
    {"lvalue",         "ID index_list"},                                         // 089
    {"index_list",     "LB expr RB index_list"},                                 // 090
    {"index_list",     "EPSILON"},                                               // 091
    {"expr",           "or_expr assign_tail"},                                   // 092
    {"assign_tail",    "assign_op expr"},                                        // 093
    {"assign_tail",    "EPSILON"},                                               // 094
    {"assign_op",      "ASSIGN"},                                                // 095
    {"assign_op",      "PLUS_ASSIGN"},                                           // 096
    {"assign_op",      "MINUS_ASSIGN"},                                          // 097
    {"assign_op",      "STAR_ASSIGN"},                                           // 098
    {"assign_op",      "SLASH_ASSIGN"},                                          // 099
    {"assign_op",      "MOD_ASSIGN"},                                            // 100
    {"or_expr",        "and_expr or_tail"},                                      // 101
    {"or_tail",        "OR and_expr or_tail"},                                   // 102
    {"or_tail",        "EPSILON"},                                               // 103
    {"and_expr",       "eq_expr and_tail"},                                      // 104
    {"and_tail",       "AND eq_expr and_tail"},                                  // 105
    {"and_tail",       "EPSILON"},                                               // 106
    {"eq_expr",        "rel_expr eq_tail"},                                      // 107
    {"eq_tail",        "eq_op rel_expr eq_tail"},                                // 108
    {"eq_tail",        "EPSILON"},                                               // 109
    {"eq_op",          "EQ"},                                                    // 110
    {"eq_op",          "NE"},                                                    // 111
    {"rel_expr",       "add_expr rel_tail"},                                     // 112
    {"rel_tail",       "rel_op add_expr rel_tail"},                              // 113
    {"rel_tail",       "EPSILON"},                                               // 114
    {"rel_op",         "LT"},                                                    // 115
    {"rel_op",         "GT"},                                                    // 116
    {"rel_op",         "LE"},                                                    // 117
    {"rel_op",         "GE"},                                                    // 118
    {"add_expr",       "mul_expr add_tail"},                                     // 119
    {"add_tail",       "PLUS mul_expr add_tail"},                                // 120
    {"add_tail",       "MINUS mul_expr add_tail"},                               // 121
    {"add_tail",       "EPSILON"},                                               // 122
    {"mul_expr",       "unary_expr mul_tail"},                                   // 123
    {"mul_tail",       "STAR unary_expr mul_tail"},                              // 124
    {"mul_tail",       "SLASH unary_expr mul_tail"},                             // 125
    {"mul_tail",       "MOD unary_expr mul_tail"},                               // 126
    {"mul_tail",       "EPSILON"},                                               // 127
    {"unary_expr",     "PLUS unary_expr"},                                       // 128
    {"unary_expr",     "MINUS unary_expr"},                                      // 129
    {"unary_expr",     "NOT unary_expr"},                                        // 130
    {"unary_expr",     "INC unary_expr"},                                        // 131
    {"unary_expr",     "DEC unary_expr"},                                        // 132
    {"unary_expr",     "NAAP LP naap_arg RP"},                                   // 133
    {"unary_expr",     "LP paren_tail"},                                         // 134
    {"unary_expr",     "primary postfix_tail"},                                  // 135
    {"paren_tail",     "type_spec RP unary_expr"},                               // 136
    {"paren_tail",     "expr RP postfix_tail"},                                  // 137
    {"naap_arg",       "type_spec"},                                             // 138
    {"naap_arg",       "expr"},                                                  // 139
    {"primary",        "ID"},                                                    // 140
    {"primary",        "INT_LIT"},                                               // 141
    {"primary",        "FLOAT_LIT"},                                             // 142
    {"primary",        "CHAR_LIT"},                                              // 143
    {"primary",        "STRING_LIT"},                                            // 144
    {"postfix_tail",   "LB expr RB postfix_tail"},                               // 145
    {"postfix_tail",   "LP arg_opt RP postfix_tail"},                            // 146
    {"postfix_tail",   "INC postfix_tail"},                                      // 147
    {"postfix_tail",   "DEC postfix_tail"},                                      // 148
    {"postfix_tail",   "EPSILON"},                                               // 149
    {"arg_opt",        "arg_list"},                                              // 150
    {"arg_opt",        "EPSILON"},                                               // 151
    {"arg_list",       "expr arg_more"},                                         // 152
    {"arg_more",       "COMMA expr arg_more"},                                   // 153
    {"arg_more",       "EPSILON"}                                                // 154
};
static const int productionCount = sizeof(grammar) / sizeof(grammar[0]);

// all token names in spec order, these are the parse table columns
static const char* terminalNames[] = {
    "INT", "FLOAT", "DOUBLE", "CHAR", "VOID", "PAKKA", "AGAR", "WARNA", "JABTAK",
    "DOHRAO", "KARO", "CHUNO", "SURAT", "BAQI", "RUKO", "JARI", "WAPAS", "NAAP",
    "DIKHAO", "PARHO", "SHURU", "KHATAM", "AND", "OR", "NOT",
    "PLUS", "MINUS", "STAR", "SLASH", "MOD", "INC", "DEC", "ASSIGN",
    "PLUS_ASSIGN", "MINUS_ASSIGN", "STAR_ASSIGN", "SLASH_ASSIGN", "MOD_ASSIGN",
    "EQ", "NE", "LT", "GT", "LE", "GE", "LP", "RP", "LB", "RB", "SEMI", "COMMA", "COLON",
    "ID", "INT_LIT", "FLOAT_LIT", "CHAR_LIT", "STRING_LIT", "EOF"
};
static const int terminalCount = sizeof(terminalNames) / sizeof(terminalNames[0]);

struct Production {
    string lhs;
    vector<string> rhs;
};

static vector<Production> prods;
static vector<string> nonTerminals;
static map<string, set<string> > firstSet;
static map<string, set<string> > followSet;
static map<string, map<string, int> > table;
static vector<string> conflicts;

static bool isTerminal(const string& name) {
    return name[0] >= 'A' && name[0] <= 'Z';
}

// EOF is shown as $ in sets, tables and traces
static string showName(const string& name) {
    if (name == "EOF") return "$";
    return name;
}

// production number with leading zeros, like 007
static string numText(int n) {
    string s = to_string(n);
    while (s.size() < 3) s = "0" + s;
    return s;
}

static string pad(const string& text, int width) {
    string s = text;
    while ((int)s.size() < width) s += " ";
    return s;
}

static vector<string> splitWords(const string& text) {
    vector<string> words;
    stringstream ss(text);
    string w;
    while (ss >> w) {
        if (w != "EPSILON") words.push_back(w);
    }
    return words;
}

static void loadGrammar() {
    prods.clear();
    nonTerminals.clear();
    for (int i = 0; i < productionCount; i++) {
        Production p;
        p.lhs = grammar[i][0];
        p.rhs = splitWords(grammar[i][1]);
        prods.push_back(p);

        bool found = false;
        for (int j = 0; j < (int)nonTerminals.size(); j++) {
            if (nonTerminals[j] == p.lhs) found = true;
        }
        if (!found) nonTerminals.push_back(p.lhs);
    }
}

// FIRST of rhs[from..end], contains EPSILON if all of it can be empty
static set<string> firstOfList(const vector<string>& rhs, int from) {
    set<string> result;
    for (int i = from; i < (int)rhs.size(); i++) {
        string sym = rhs[i];
        if (isTerminal(sym)) {
            result.insert(sym);
            return result;
        }
        set<string>& f = firstSet[sym];
        for (set<string>::iterator it = f.begin(); it != f.end(); it++) {
            if (*it != "EPSILON") result.insert(*it);
        }
        if (f.count("EPSILON") == 0) return result;
    }
    result.insert("EPSILON");
    return result;
}

static void computeFirst() {
    firstSet.clear();
    bool changed = true;
    while (changed) {
        changed = false;
        for (int i = 0; i < (int)prods.size(); i++) {
            set<string> f = firstOfList(prods[i].rhs, 0);
            for (set<string>::iterator it = f.begin(); it != f.end(); it++) {
                if (firstSet[prods[i].lhs].insert(*it).second) changed = true;
            }
        }
    }
}

static void computeFollow() {
    followSet.clear();
    followSet["program"].insert("EOF");
    bool changed = true;
    while (changed) {
        changed = false;
        for (int i = 0; i < (int)prods.size(); i++) {
            Production& p = prods[i];
            for (int j = 0; j < (int)p.rhs.size(); j++) {
                string sym = p.rhs[j];
                if (isTerminal(sym)) continue;

                set<string> f = firstOfList(p.rhs, j + 1);
                for (set<string>::iterator it = f.begin(); it != f.end(); it++) {
                    if (*it != "EPSILON" && followSet[sym].insert(*it).second) changed = true;
                }
                // if the rest can be empty, FOLLOW(lhs) also goes to FOLLOW(sym)
                if (f.count("EPSILON")) {
                    set<string> lhsFollow = followSet[p.lhs];
                    for (set<string>::iterator it = lhsFollow.begin(); it != lhsFollow.end(); it++) {
                        if (followSet[sym].insert(*it).second) changed = true;
                    }
                }
            }
        }
    }
}

static void setCell(const string& nt, const string& t, int num) {
    if (table[nt].count(t) == 0) {
        table[nt][t] = num;
        return;
    }
    int old = table[nt][t];
    if (old == num) return;

    // dangling else from section 6.2, always pick 059
    if (nt == "else_part" && t == "WARNA") {
        table[nt][t] = 59;
        conflicts.push_back("M[else_part, WARNA] = 059 and 060, resolved to 059");
        return;
    }
    conflicts.push_back("M[" + nt + ", " + t + "] = " + numText(old) + " and " + numText(num) + ", kept " + numText(old));
}

static void buildTable() {
    table.clear();
    conflicts.clear();
    for (int i = 0; i < (int)prods.size(); i++) {
        int num = i + 1;
        set<string> f = firstOfList(prods[i].rhs, 0);
        for (set<string>::iterator it = f.begin(); it != f.end(); it++) {
            if (*it != "EPSILON") setCell(prods[i].lhs, *it, num);
        }
        if (f.count("EPSILON")) {
            set<string>& fol = followSet[prods[i].lhs];
            for (set<string>::iterator it = fol.begin(); it != fol.end(); it++) {
                setCell(prods[i].lhs, *it, num);
            }
        }
    }
}

void buildParser() {
    loadGrammar();
    computeFirst();
    computeFollow();
    buildTable();
}

void printGrammarInfo(ostream& out) {
    out << "Grammar: " << prods.size() << " productions, " << nonTerminals.size() << " non-terminals" << endl;
    for (int i = 0; i < (int)conflicts.size(); i++) {
        out << "Conflict: " << conflicts[i] << endl;
    }
}

// prints a set in the same order as the table columns
static string setText(const set<string>& s) {
    string out = "{ ";
    bool first = true;
    for (int i = 0; i < terminalCount; i++) {
        if (s.count(terminalNames[i])) {
            if (!first) out += ", ";
            out += showName(terminalNames[i]);
            first = false;
        }
    }
    if (s.count("EPSILON")) {
        if (!first) out += ", ";
        out += "EPSILON";
    }
    return out + " }";
}

void printFirstFollow(ostream& out) {
    for (int i = 0; i < (int)nonTerminals.size(); i++) {
        out << "FIRST(" << nonTerminals[i] << ") = " << setText(firstSet[nonTerminals[i]]) << endl;
    }
    out << endl;
    for (int i = 0; i < (int)nonTerminals.size(); i++) {
        out << "FOLLOW(" << nonTerminals[i] << ") = " << setText(followSet[nonTerminals[i]]) << endl;
    }
}

void printParseTable(ostream& out) {
    int rowWidth = 12;
    for (int i = 0; i < (int)nonTerminals.size(); i++) {
        if ((int)nonTerminals[i].size() > rowWidth) rowWidth = nonTerminals[i].size();
    }
    rowWidth += 2;

    int cellWidth = 3;
    for (int i = 0; i < terminalCount; i++) {
        int len = showName(terminalNames[i]).size();
        if (len > cellWidth) cellWidth = len;
    }
    cellWidth += 2;

    out << pad("Non-terminal", rowWidth);
    for (int i = 0; i < terminalCount; i++) out << pad(showName(terminalNames[i]), cellWidth);
    out << endl;

    for (int i = 0; i < (int)nonTerminals.size(); i++) {
        string nt = nonTerminals[i];
        out << pad(nt, rowWidth);
        for (int j = 0; j < terminalCount; j++) {
            string cell = "-";
            if (table[nt].count(terminalNames[j])) cell = numText(table[nt][terminalNames[j]]);
            out << pad(cell, cellWidth);
        }
        out << endl;
    }
}

static string stackText(const vector<string>& st) {
    string out;
    for (int i = 0; i < (int)st.size(); i++) {
        if (i > 0) out += " ";
        out += st[i];
    }
    return out;
}

static string inputText(const vector<Token>& tokens, int from) {
    string out;
    for (int i = from; i < (int)tokens.size(); i++) {
        if (i > from) out += " ";
        out += showName(tokens[i].type);
    }
    return out;
}

static string tokenText(const Token& t) {
    if (t.type == "EOF") return "end of input ($)";
    return t.type + " '" + showLexeme(t.lexeme) + "'";
}

static string errorAt(const Token& t, const string& msg) {
    return "Syntax error at line " + to_string(t.line) + ", column " + to_string(t.col) + ": " + msg;
}

static int newNode(vector<Node>& tree, const string& symbol) {
    Node n;
    n.symbol = symbol;
    n.token = -1;
    tree.push_back(n);
    return tree.size() - 1;
}

bool parseTokens(const vector<Token>& tokens, ostream& trace, string& error, vector<Node>& tree) {
    vector<string> st;
    vector<int> ids;
    tree.clear();
    st.push_back("$");
    ids.push_back(-1);
    st.push_back("program");
    ids.push_back(newNode(tree, "program"));
    int i = 0;

    trace << "Stack | Input | Action" << endl;
    while (true) {
        string top = st.back();
        int id = ids.back();
        const Token& tok = tokens[i];
        string row = stackText(st) + " | " + inputText(tokens, i) + " | ";

        if (isTerminal(top)) {
            if (top != tok.type) {
                error = errorAt(tok, "expected " + top + " but found " + tokenText(tok));
                trace << row << "error: expected " << top << ", found " << showName(tok.type) << endl;
                return false;
            }
            trace << row << "match " << top << endl;
            tree[id].token = i;
            st.pop_back();
            ids.pop_back();
            i++;

            // EOF is matched once, then only the bottom $ should be left
            if (top == "EOF") {
                trace << stackText(st) << " |  | accept" << endl;
                return true;
            }
            continue;
        }

        if (table[top].count(tok.type) == 0) {
            error = errorAt(tok, "unexpected " + tokenText(tok) + " while parsing " + top);
            trace << row << "error: no entry for M[" << top << ", " << showName(tok.type) << "]" << endl;
            return false;
        }

        int num = table[top][tok.type];
        trace << row << numText(num) << endl;
        st.pop_back();
        ids.pop_back();

        vector<string>& rhs = prods[num - 1].rhs;
        vector<int> kids;
        for (int j = 0; j < (int)rhs.size(); j++) kids.push_back(newNode(tree, rhs[j]));
        tree[id].kids = kids;

        // push the right side in reverse so the first symbol is on top
        for (int j = (int)rhs.size() - 1; j >= 0; j--) {
            st.push_back(rhs[j]);
            ids.push_back(kids[j]);
        }
    }
}
