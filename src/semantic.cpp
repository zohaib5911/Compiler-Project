#include "semantic.h"

struct Param {
    string type;
    bool isArray;
};

struct Symbol {
    string name;
    string kind;
    string type;
    vector<int> dims;
    vector<Param> params;
    bool defined;
    string scope;
    int level;
    int line;
    int col;
};

// type is char, int, float, double, void, string, func or error
struct Value {
    string type;
    int dims;
    bool lvalue;
    bool isConst;
    int sym;
    int line;
    int col;
};

static vector<Node> tree;
static vector<Token> toks;
static vector<Symbol> symbols;
static vector<vector<int> > scopes;
static vector<string> errorList;
static string scopeName;
static string funcName;
static string funcType;
static int loopDepth;
static int switchDepth;

static Value eval(int n);
static void checkStmt(int n);
static void checkBlock(int n, bool newScope);

static int kid(int n, int i) {
    return tree[n].kids[i];
}

static string sym(int n) {
    return tree[n].symbol;
}

static bool isEmpty(int n) {
    return tree[n].kids.empty() && tree[n].token < 0;
}

static const Token& tok(int n) {
    return toks[tree[n].token];
}

static int firstToken(int n) {
    if (tree[n].token >= 0) return tree[n].token;
    for (int i = 0; i < (int)tree[n].kids.size(); i++) {
        int t = firstToken(kid(n, i));
        if (t >= 0) return t;
    }
    return 0;
}

static void error(int line, int col, const string& msg) {
    errorList.push_back("Semantic error at line " + to_string(line) + ", column " + to_string(col) + ": " + msg);
}

static void errorAt(int n, const string& msg) {
    const Token& t = toks[firstToken(n)];
    error(t.line, t.col, msg);
}

static long long toNumber(const string& digits) {
    long long v = 0;
    for (int i = 0; i < (int)digits.size() && v < 100000000LL; i++) v = v * 10 + (digits[i] - '0');
    return v;
}

static int charValue(const string& lexeme) {
    if (lexeme[1] != '\\') return (unsigned char)lexeme[1];
    char e = lexeme[2];
    if (e == 'n') return 10;
    if (e == 't') return 9;
    if (e == '0') return 0;
    return (unsigned char)e;
}

static int rankOf(const string& type) {
    if (type == "char") return 1;
    if (type == "int") return 2;
    if (type == "float") return 3;
    if (type == "double") return 4;
    return 0;
}

static bool isInteger(const string& type) {
    return type == "int" || type == "char";
}

// char -> int -> float -> double, and char is always promoted to int
static string wider(const string& a, const string& b) {
    int r = rankOf(a);
    if (rankOf(b) > r) r = rankOf(b);
    if (r == 4) return "double";
    if (r == 3) return "float";
    return "int";
}

static string typeOf(int typeSpec) {
    return tok(kid(typeSpec, 0)).lexeme;
}

static string typeText(const Symbol& s) {
    string text = s.type;
    if (s.kind == "function") {
        text += "(";
        for (int i = 0; i < (int)s.params.size(); i++) {
            if (i > 0) text += ", ";
            text += s.params[i].type;
            if (s.params[i].isArray) text += "[]";
        }
        return text + ")";
    }
    for (int i = 0; i < (int)s.dims.size(); i++) {
        if (s.dims[i] < 0) text += "[]";
        else text += "[" + to_string(s.dims[i]) + "]";
    }
    return text;
}

// ---------- symbol table ----------

static Symbol newSymbol(const string& kind, const string& type, const Token& t) {
    Symbol s;
    s.name = t.lexeme;
    s.kind = kind;
    s.type = type;
    s.defined = false;
    s.level = 0;
    s.line = t.line;
    s.col = t.col;
    return s;
}

static int findInScope(const vector<int>& scope, const string& name) {
    for (int i = 0; i < (int)scope.size(); i++) {
        if (symbols[scope[i]].name == name) return scope[i];
    }
    return -1;
}

static int lookup(const string& name) {
    for (int i = (int)scopes.size() - 1; i >= 0; i--) {
        int k = findInScope(scopes[i], name);
        if (k >= 0) return k;
    }
    return -1;
}

static int addSymbol(Symbol s) {
    int old = findInScope(scopes.back(), s.name);
    if (old >= 0) {
        error(s.line, s.col, "'" + s.name + "' is already declared in this scope (line " + to_string(symbols[old].line) + ")");
        return -1;
    }
    s.scope = scopeName;
    s.level = scopes.size() - 1;
    symbols.push_back(s);
    scopes.back().push_back(symbols.size() - 1);
    return symbols.size() - 1;
}

// ---------- expressions ----------

static Value makeValue(const string& type, int line, int col) {
    Value v;
    v.type = type;
    v.dims = 0;
    v.lvalue = false;
    v.isConst = false;
    v.sym = -1;
    v.line = line;
    v.col = col;
    return v;
}

static string nameOf(const Value& v) {
    if (v.sym >= 0) return symbols[v.sym].name;
    return "";
}

// reports an error if v cannot be used as a normal value
static bool useValue(const Value& v) {
    string msg;
    if (v.type == "error") return false;
    if (v.type == "string") msg = "a string can only be used in dikhao or to initialize a char array";
    else if (v.type == "func") msg = "function '" + nameOf(v) + "' must be called with ( )";
    else if (v.dims > 0) msg = "array '" + nameOf(v) + "' cannot be used as a value without an index";
    else if (v.type == "void") msg = "a void value cannot be used here";
    else return true;
    error(v.line, v.col, msg);
    return false;
}

static bool checkChangeable(const Value& v, const string& what) {
    if (v.type == "error") return false;
    if (!v.lvalue || v.dims > 0) {
        error(v.line, v.col, what + " must be a variable or array element");
        return false;
    }
    if (v.isConst) {
        error(v.line, v.col, "pakka variable '" + nameOf(v) + "' cannot be changed");
        return false;
    }
    return true;
}

static void checkIndex(const Value& index) {
    if (useValue(index) && !isInteger(index.type)) {
        error(index.line, index.col, "array index must be int or char");
    }
}

static void collectArgs(int argList, vector<int>& args) {
    args.push_back(kid(argList, 0));
    int more = kid(argList, 1);
    while (!isEmpty(more)) {
        args.push_back(kid(more, 1));
        more = kid(more, 2);
    }
}

static Value evalName(int idNode) {
    const Token& t = tok(idNode);
    Value v = makeValue("error", t.line, t.col);
    int k = lookup(t.lexeme);
    if (k < 0) {
        error(t.line, t.col, "'" + t.lexeme + "' is not declared");
        return v;
    }
    v.sym = k;
    if (symbols[k].kind == "function") {
        v.type = "func";
    } else if (symbols[k].type != "void") {
        v.type = symbols[k].type;
        v.dims = symbols[k].dims.size();
        v.lvalue = true;
        v.isConst = symbols[k].kind == "constant";
    }
    return v;
}

static Value evalPrimary(int n) {
    int first = kid(n, 0);
    const Token& t = tok(first);
    if (t.type == "ID") return evalName(first);
    if (t.type == "INT_LIT") return makeValue("int", t.line, t.col);
    if (t.type == "FLOAT_LIT") return makeValue("double", t.line, t.col);
    if (t.type == "CHAR_LIT") return makeValue("char", t.line, t.col);
    return makeValue("string", t.line, t.col);
}

static Value callFunction(const Value& f, int argOpt) {
    vector<int> args;
    if (!isEmpty(argOpt)) collectArgs(kid(argOpt, 0), args);
    Value result = makeValue("error", f.line, f.col);

    if (f.type != "func") {
        if (f.type != "error") error(f.line, f.col, "only a declared function can be called");
        for (int i = 0; i < (int)args.size(); i++) eval(args[i]);
        return result;
    }

    Symbol s = symbols[f.sym];
    if (args.size() != s.params.size()) {
        error(f.line, f.col, "function '" + s.name + "' needs " + to_string(s.params.size()) +
              " argument(s) but got " + to_string(args.size()));
    }
    for (int i = 0; i < (int)args.size(); i++) {
        Value a = eval(args[i]);
        if (i >= (int)s.params.size()) continue;
        if (s.params[i].isArray) {
            if (a.type != "error" && (a.dims != 1 || a.type != s.params[i].type)) {
                error(a.line, a.col, "argument " + to_string(i + 1) + " of '" + s.name + "' must be a " + s.params[i].type + " array");
            }
        } else {
            useValue(a);
        }
    }
    result.type = s.type;
    return result;
}

// handles [ ], ( ), ++ and -- after a value, index_list has the same shape for [ ]
static Value applyPostfix(Value v, int tail) {
    while (!isEmpty(tail)) {
        int op = kid(tail, 0);
        string s = sym(op);
        if (s == "LB") {
            checkIndex(eval(kid(tail, 1)));
            if (v.type != "error" && v.dims == 0) {
                if (v.sym >= 0) errorAt(op, "'" + nameOf(v) + "' is not an array");
                else errorAt(op, "only an array can be indexed");
                v.type = "error";
            } else if (v.type != "error") {
                v.dims--;
            }
            tail = kid(tail, 3);
        } else if (s == "LP") {
            v = callFunction(v, kid(tail, 1));
            tail = kid(tail, 3);
        } else {
            bool ok = checkChangeable(v, "operand of " + tok(op).lexeme);
            v = makeValue(ok ? v.type : "error", v.line, v.col);
            tail = kid(tail, 1);
        }
    }
    return v;
}

static Value evalUnary(int n) {
    int first = kid(n, 0);
    string s = sym(first);
    const Token& t = toks[firstToken(first)];
    Value result = makeValue("error", t.line, t.col);

    if (s == "primary") return applyPostfix(evalPrimary(first), kid(n, 1));

    if (s == "PLUS" || s == "MINUS") {
        Value v = eval(kid(n, 1));
        if (useValue(v)) result.type = wider(v.type, "int");
    } else if (s == "NOT") {
        if (useValue(eval(kid(n, 1)))) result.type = "int";
    } else if (s == "INC" || s == "DEC") {
        Value v = eval(kid(n, 1));
        if (checkChangeable(v, "operand of " + t.lexeme)) result.type = v.type;
    } else if (s == "NAAP") {
        int arg = kid(kid(n, 2), 0);
        if (sym(arg) == "type_spec") {
            if (typeOf(arg) == "void") errorAt(arg, "void can only be used as a function return type");
        } else {
            Value v = eval(arg);
            if (v.dims == 0) useValue(v);
        }
        result.type = "int";
    } else {
        int paren = kid(n, 1);
        if (sym(kid(paren, 0)) == "type_spec") {
            string castType = typeOf(kid(paren, 0));
            Value v = eval(kid(paren, 2));
            if (castType == "void") errorAt(kid(paren, 0), "void can only be used as a function return type");
            else if (useValue(v)) result.type = castType;
        } else {
            return applyPostfix(eval(kid(paren, 0)), kid(paren, 2));
        }
    }
    return result;
}

static Value binary(int op, const Value& a, const Value& b) {
    string s = sym(op);
    Value result = makeValue("error", a.line, a.col);
    bool okA = useValue(a);
    bool okB = useValue(b);
    if (!okA || !okB) return result;

    if (s == "MOD") {
        if (isInteger(a.type) && isInteger(b.type)) result.type = "int";
        else errorAt(op, "% only works on int or char values");
    } else if (s == "PLUS" || s == "MINUS" || s == "STAR" || s == "SLASH") {
        result.type = wider(a.type, b.type);
    } else {
        result.type = "int";
    }
    return result;
}

// or_expr, and_expr, eq_expr, rel_expr, add_expr and mul_expr all look like: first tail
static Value evalChain(int n) {
    Value left = eval(kid(n, 0));
    int tail = kid(n, 1);
    while (!isEmpty(tail)) {
        int op = kid(tail, 0);
        if (tree[op].token < 0) op = kid(op, 0);
        Value right = eval(kid(tail, 1));
        left = binary(op, left, right);
        tail = kid(tail, 2);
    }
    return left;
}

static Value evalAssign(int n) {
    Value left = eval(kid(n, 0));
    int tail = kid(n, 1);
    if (isEmpty(tail)) return left;

    int op = kid(kid(tail, 0), 0);
    Value right = eval(kid(tail, 1));
    bool okLeft = checkChangeable(left, "left side of " + tok(op).lexeme);
    bool okRight = useValue(right);
    if (okLeft && okRight && sym(op) == "MOD_ASSIGN" && (!isInteger(left.type) || !isInteger(right.type))) {
        errorAt(op, "% only works on int or char values");
    }
    return makeValue(okLeft ? left.type : "error", left.line, left.col);
}

static Value eval(int n) {
    string s = sym(n);
    if (s == "expr") return evalAssign(n);
    if (s == "unary_expr") return evalUnary(n);
    return evalChain(n);
}

static void checkCondition(int expr) {
    useValue(eval(expr));
}

static void checkExprStmt(int expr) {
    Value v = eval(expr);
    if (v.type != "void") useValue(v);
}

// ---------- declarations ----------

static void checkInitializer(int n, const string& type, bool isArray) {
    if (sym(kid(n, 0)) == "expr") {
        Value v = eval(kid(n, 0));
        if (v.type == "string" && isArray && type == "char") return;
        useValue(v);
        return;
    }
    int list = kid(n, 1);
    checkInitializer(kid(list, 0), type, isArray);
    int more = kid(list, 1);
    while (!isEmpty(more)) {
        checkInitializer(kid(more, 1), type, isArray);
        more = kid(more, 2);
    }
}

static void declareVariable(int idNode, int dims, int init, const string& type, bool isConst) {
    const Token& t = tok(idNode);
    Symbol s = newSymbol(isConst ? "constant" : "variable", type, t);
    if (type == "void") error(t.line, t.col, "variable '" + t.lexeme + "' cannot be void");

    while (!isEmpty(dims)) {
        const Token& size = tok(kid(dims, 1));
        long long v = toNumber(size.lexeme);
        if (v <= 0) error(size.line, size.col, "array size must be positive");
        s.dims.push_back((int)v);
        dims = kid(dims, 3);
    }
    addSymbol(s);

    if (isEmpty(init)) {
        if (isConst) error(t.line, t.col, "pakka variable '" + t.lexeme + "' must have an initializer");
        return;
    }
    checkInitializer(kid(init, 1), type, !s.dims.empty());
}

static void checkDeclMore(int more, const string& type, bool isConst) {
    while (!isEmpty(more)) {
        int d = kid(more, 1);
        declareVariable(kid(d, 0), kid(d, 1), kid(d, 2), type, isConst);
        more = kid(more, 2);
    }
}

static void checkDeclList(int list, const string& type, bool isConst) {
    int d = kid(list, 0);
    declareVariable(kid(d, 0), kid(d, 1), kid(d, 2), type, isConst);
    checkDeclMore(kid(list, 1), type, isConst);
}

static void checkDeclCore(int n) {
    bool isConst = !isEmpty(kid(n, 0));
    checkDeclList(kid(n, 2), typeOf(kid(n, 1)), isConst);
}

// ---------- statements ----------

static void checkCases(int list) {
    vector<long long> labels;
    int defaults = 0;
    while (!isEmpty(list)) {
        int c = kid(list, 0);
        if (sym(kid(c, 0)) == "SURAT") {
            int label = kid(c, 1);
            long long value;
            string text;
            if (sym(kid(label, 0)) == "MINUS") {
                text = "-" + tok(kid(label, 1)).lexeme;
                value = -toNumber(tok(kid(label, 1)).lexeme);
            } else if (sym(kid(label, 0)) == "INT_LIT") {
                text = tok(kid(label, 0)).lexeme;
                value = toNumber(text);
            } else {
                text = tok(kid(label, 0)).lexeme;
                value = charValue(text);
            }

            bool repeated = false;
            for (int i = 0; i < (int)labels.size(); i++) {
                if (labels[i] == value) repeated = true;
            }
            if (repeated) errorAt(label, "duplicate case label " + text);
            else labels.push_back(value);
            c = kid(c, 3);
        } else {
            defaults++;
            if (defaults > 1) errorAt(c, "chuno can only have one baqi");
            c = kid(c, 2);
        }

        while (!isEmpty(c)) {
            checkStmt(kid(c, 0));
            c = kid(c, 1);
        }
        list = kid(list, 1);
    }
}

static void checkStmt(int n) {
    int s = kid(n, 0);
    string k = sym(s);

    if (k == "block") {
        checkBlock(s, true);
    } else if (k == "expr_stmt") {
        if (sym(kid(s, 0)) == "expr") checkExprStmt(kid(s, 0));
    } else if (k == "agar_stmt") {
        checkCondition(kid(s, 2));
        checkStmt(kid(s, 4));
        int elsePart = kid(s, 5);
        if (!isEmpty(elsePart)) checkStmt(kid(elsePart, 1));
    } else if (k == "jabtak_stmt") {
        checkCondition(kid(s, 2));
        loopDepth++;
        checkStmt(kid(s, 4));
        loopDepth--;
    } else if (k == "karo_stmt") {
        loopDepth++;
        checkStmt(kid(s, 1));
        loopDepth--;
        checkCondition(kid(s, 4));
    } else if (k == "dohrao_stmt") {
        scopes.push_back(vector<int>());
        int init = kid(s, 2);
        if (!isEmpty(init)) {
            if (sym(kid(init, 0)) == "decl_core") checkDeclCore(kid(init, 0));
            else checkExprStmt(kid(init, 0));
        }
        if (!isEmpty(kid(s, 4))) checkCondition(kid(kid(s, 4), 0));
        if (!isEmpty(kid(s, 6))) checkExprStmt(kid(kid(s, 6), 0));
        loopDepth++;
        checkStmt(kid(s, 8));
        loopDepth--;
        scopes.pop_back();
    } else if (k == "chuno_stmt") {
        checkCondition(kid(s, 2));
        switchDepth++;
        checkCases(kid(s, 5));
        switchDepth--;
    } else if (k == "ruko_stmt") {
        if (loopDepth == 0 && switchDepth == 0) errorAt(s, "ruko can only be used inside jabtak, dohrao, karo or chuno");
    } else if (k == "jari_stmt") {
        if (loopDepth == 0) errorAt(s, "jari can only be used inside jabtak, dohrao or karo");
    } else if (k == "wapas_stmt") {
        int tail = kid(s, 1);
        if (sym(kid(tail, 0)) == "expr") {
            Value v = eval(kid(tail, 0));
            if (funcType == "void") errorAt(s, "void function '" + funcName + "' cannot return a value");
            else useValue(v);
        } else if (funcType != "void") {
            errorAt(s, "function '" + funcName + "' must return a value");
        }
    } else if (k == "dikhao_stmt") {
        vector<int> args;
        collectArgs(kid(s, 2), args);
        for (int i = 0; i < (int)args.size(); i++) {
            Value v = eval(args[i]);
            if (v.type != "string") useValue(v);
        }
    } else if (k == "parho_stmt") {
        int list = kid(s, 2);
        int lv = kid(list, 0);
        int more = kid(list, 1);
        while (true) {
            Value v = applyPostfix(evalName(kid(lv, 0)), kid(lv, 1));
            checkChangeable(v, "argument of parho");
            if (isEmpty(more)) break;
            lv = kid(more, 1);
            more = kid(more, 2);
        }
    }
}

static void checkBlock(int n, bool newScope) {
    if (newScope) scopes.push_back(vector<int>());
    int items = kid(n, 1);
    while (!isEmpty(items)) {
        int item = kid(kid(items, 0), 0);
        if (sym(item) == "var_decl") checkDeclCore(kid(item, 0));
        else checkStmt(item);
        items = kid(items, 1);
    }
    if (newScope) scopes.pop_back();
}

// ---------- functions and program ----------

static bool sameSignature(const Symbol& a, const Symbol& b) {
    if (a.type != b.type || a.params.size() != b.params.size()) return false;
    for (int i = 0; i < (int)a.params.size(); i++) {
        if (a.params[i].type != b.params[i].type || a.params[i].isArray != b.params[i].isArray) return false;
    }
    return true;
}

static void checkFunction(const string& type, int idNode, int tail) {
    const Token& t = tok(idNode);
    Symbol f = newSymbol("function", type, t);

    vector<int> params;
    int list = kid(tail, 1);
    if (!isEmpty(list)) {
        params.push_back(kid(list, 0));
        int more = kid(list, 1);
        while (!isEmpty(more)) {
            params.push_back(kid(more, 1));
            more = kid(more, 2);
        }
    }
    for (int i = 0; i < (int)params.size(); i++) {
        Param p;
        p.type = typeOf(kid(params[i], 0));
        p.isArray = !isEmpty(kid(params[i], 2));
        f.params.push_back(p);
    }

    int body = kid(kid(tail, 3), 0);
    bool hasBody = sym(body) == "block";
    f.defined = hasBody;

    int old = findInScope(scopes[0], f.name);
    if (old >= 0 && symbols[old].kind == "function") {
        if (!sameSignature(symbols[old], f)) error(t.line, t.col, "function '" + f.name + "' does not match its earlier declaration");
        else if (hasBody && symbols[old].defined) error(t.line, t.col, "function '" + f.name + "' is already defined");
        if (hasBody) symbols[old].defined = true;
    } else {
        addSymbol(f);
    }

    // parameters of a prototype are checked but not kept in the symbol table
    int before = symbols.size();
    scopes.push_back(vector<int>());
    scopeName = f.name;
    for (int i = 0; i < (int)params.size(); i++) {
        Symbol p = newSymbol("parameter", f.params[i].type, tok(kid(params[i], 1)));
        if (p.type == "void") error(p.line, p.col, "parameter '" + p.name + "' cannot be void");
        if (f.params[i].isArray) p.dims.push_back(-1);
        addSymbol(p);
    }

    if (hasBody) {
        funcName = f.name;
        funcType = f.type;
        loopDepth = 0;
        switchDepth = 0;
        checkBlock(body, false);
    } else {
        symbols.resize(before);
    }
    scopes.pop_back();
    scopeName = "global";
}

static void checkExtDecl(int n) {
    if (sym(kid(n, 0)) == "PAKKA") {
        checkDeclList(kid(n, 2), typeOf(kid(n, 1)), true);
        return;
    }
    string type = typeOf(kid(n, 0));
    int tail = kid(n, 2);
    if (sym(kid(tail, 0)) == "LP") {
        checkFunction(type, kid(n, 1), tail);
    } else {
        declareVariable(kid(n, 1), kid(tail, 0), kid(tail, 1), type, false);
        checkDeclMore(kid(tail, 2), type, false);
    }
}

static void checkAsal() {
    int k = findInScope(scopes[0], "asal");
    if (k < 0 || symbols[k].kind != "function" || !symbols[k].defined) {
        int line = 1, col = 1;
        if (k >= 0) {
            line = symbols[k].line;
            col = symbols[k].col;
        }
        error(line, col, "program must define the function asal");
    } else if (symbols[k].type != "int" || !symbols[k].params.empty()) {
        error(symbols[k].line, symbols[k].col, "asal must return int and take no parameters");
    }
}

bool runSemantic(const vector<Node>& parseTree, const vector<Token>& tokens, vector<string>& errors) {
    tree = parseTree;
    toks = tokens;
    symbols.clear();
    scopes.clear();
    errorList.clear();
    scopes.push_back(vector<int>());
    scopeName = "global";

    int list = kid(0, 0);
    while (!isEmpty(list)) {
        checkExtDecl(kid(list, 0));
        list = kid(list, 1);
    }
    checkAsal();

    errors = errorList;
    return errorList.empty();
}

static string pad(const string& text, int width) {
    string s = text;
    while ((int)s.size() < width) s += " ";
    return s;
}

void printSymbols(ostream& out) {
    int w[4] = {4, 4, 4, 5};
    for (int i = 0; i < (int)symbols.size(); i++) {
        if ((int)symbols[i].name.size() > w[0]) w[0] = symbols[i].name.size();
        if ((int)symbols[i].kind.size() > w[1]) w[1] = symbols[i].kind.size();
        if ((int)typeText(symbols[i]).size() > w[2]) w[2] = typeText(symbols[i]).size();
        if ((int)symbols[i].scope.size() > w[3]) w[3] = symbols[i].scope.size();
    }

    out << pad("Name", w[0] + 2) << pad("Kind", w[1] + 2) << pad("Type", w[2] + 2)
        << pad("Scope", w[3] + 2) << "Level  Line" << endl;
    for (int i = 0; i < (int)symbols.size(); i++) {
        const Symbol& s = symbols[i];
        out << pad(s.name, w[0] + 2) << pad(s.kind, w[1] + 2) << pad(typeText(s), w[2] + 2)
            << pad(s.scope, w[3] + 2) << pad(to_string(s.level), 7) << s.line << endl;
    }
}
