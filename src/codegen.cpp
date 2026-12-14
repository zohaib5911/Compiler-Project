#include "codegen.h"
#include <map>
#include <set>

struct Var {
    string name;
    string type;
    vector<int> dims;
    bool isFunc;
};

// an array element keeps its base in addr and its offset in index
struct Operand {
    string addr;
    string type;
    string index;
    vector<int> dims;
    int var;
};

static vector<Node> tree;
static vector<Token> toks;
static vector<string> code;
static vector<Var> vars;
static vector<map<string, int> > scopes;
static set<string> used;
static set<string> globalNames;
static vector<string> breakLabels;
static vector<string> continueLabels;
static int temps;
static int labels;
static map<string, map<string, string> > types;
static string funcName;

static Operand gen(int n);
static void genStmt(int n);
static void genBlock(int n);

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

static string typeOf(int typeSpec) {
    return tok(kid(typeSpec, 0)).lexeme;
}

static string newTemp(const string& type) {
    string t = "t" + to_string(++temps);
    types[funcName][t] = type;
    return t;
}

static string newLabel() {
    return "L" + to_string(++labels);
}

static void emit(const string& s) {
    code.push_back("    " + s);
}

static void place(const string& label) {
    code.push_back(label + ":");
}

// ---------- names ----------

static bool looksGenerated(const string& s) {
    if (s.size() < 2 || (s[0] != 't' && s[0] != 'L')) return false;
    for (int i = 1; i < (int)s.size(); i++) {
        if (s[i] < '0' || s[i] > '9') return false;
    }
    return true;
}

// shadowed names get a number so every variable of a funcName has its own name
static string uniqueName(const string& name) {
    string s = name;
    for (int k = 2; used.count(s) || looksGenerated(s); k++) s = name + "_" + to_string(k);
    used.insert(s);
    if (scopes.size() == 1) globalNames.insert(s);
    return s;
}

static int declare(const string& name, const string& type, const vector<int>& dims, bool isFunc) {
    Var v;
    v.name = isFunc ? name : uniqueName(name);
    v.type = type;
    v.dims = dims;
    v.isFunc = isFunc;
    if (isFunc) {
        used.insert(name);
        globalNames.insert(name);
        types[""][name] = type + "()";
    } else if (dims.empty()) {
        types[funcName][v.name] = type;
    } else {
        int size = 1;
        for (int i = 0; i < (int)dims.size(); i++) size *= dims[i];
        types[funcName][v.name] = type + (size < 0 ? "[]" : "[" + to_string(size) + "]");
    }
    vars.push_back(v);
    scopes.back()[name] = vars.size() - 1;
    return vars.size() - 1;
}

static int lookup(const string& name) {
    for (int i = (int)scopes.size() - 1; i >= 0; i--) {
        if (scopes[i].count(name)) return scopes[i][name];
    }
    return -1;
}

// ---------- values ----------

static Operand rvalue(const string& addr, const string& type) {
    Operand v;
    v.addr = addr;
    v.type = type;
    v.var = -1;
    return v;
}

static string load(const Operand& v) {
    if (v.index.empty()) return v.addr;
    string t = newTemp(v.type);
    emit(t + " = " + v.addr + "[" + v.index + "]");
    return t;
}

static void store(const Operand& v, const string& x) {
    if (v.index.empty()) emit(v.addr + " = " + x);
    else emit(v.addr + "[" + v.index + "] = " + x);
}

static string arrayAddress(const Operand& v) {
    if (v.index.empty()) return v.addr;
    string t = newTemp(v.type + "[]");
    emit(t + " = &" + v.addr + "[" + v.index + "]");
    return t;
}

static int rankOf(const string& type) {
    if (type == "double") return 4;
    if (type == "float") return 3;
    return 2;
}

static string wider(const string& a, const string& b) {
    int r = max(rankOf(a), rankOf(b));
    if (r == 4) return "double";
    if (r == 3) return "float";
    return "int";
}

static int sizeOf(const string& type) {
    if (type == "char") return 1;
    if (type == "double") return 8;
    return 4;
}

static string opText(const string& op) {
    static map<string, string> text;
    if (text.empty()) {
        text["PLUS"] = "+"; text["MINUS"] = "-"; text["STAR"] = "*"; text["SLASH"] = "/"; text["MOD"] = "%";
        text["LT"] = "<"; text["GT"] = ">"; text["LE"] = "<="; text["GE"] = ">=";
        text["EQ"] = "=="; text["NE"] = "!=";
        text["PLUS_ASSIGN"] = "+"; text["MINUS_ASSIGN"] = "-"; text["STAR_ASSIGN"] = "*";
        text["SLASH_ASSIGN"] = "/"; text["MOD_ASSIGN"] = "%";
    }
    return text[op];
}

// ---------- expressions ----------

static Operand applyIndex(Operand v, int expr) {
    string i = load(gen(expr));
    int stride = 1;
    for (int k = 1; k < (int)v.dims.size(); k++) stride *= v.dims[k];
    string offset = i;
    if (stride != 1) {
        offset = newTemp("int");
        emit(offset + " = " + i + " * " + to_string(stride));
    }
    if (!v.index.empty()) {
        string t = newTemp("int");
        emit(t + " = " + v.index + " + " + offset);
        offset = t;
    }
    v.index = offset;
    v.dims.erase(v.dims.begin());
    return v;
}

static Operand step(const Operand& v, const string& op, bool postfix) {
    string old = load(v);
    if (postfix && v.index.empty()) {
        string copy = newTemp(v.type);
        emit(copy + " = " + old);
        old = copy;
    }
    string t = newTemp(v.type);
    emit(t + " = " + old + " " + op + " 1");
    store(v, t);
    return rvalue(postfix ? old : t, v.type);
}

static Operand call(const Operand& f, int argOpt) {
    vector<string> args;
    if (!isEmpty(argOpt)) {
        int list = kid(argOpt, 0);
        Operand a = gen(kid(list, 0));
        args.push_back(a.dims.empty() ? load(a) : arrayAddress(a));
        for (int more = kid(list, 1); !isEmpty(more); more = kid(more, 2)) {
            a = gen(kid(more, 1));
            args.push_back(a.dims.empty() ? load(a) : arrayAddress(a));
        }
    }
    for (int i = 0; i < (int)args.size(); i++) emit("param " + args[i]);

    const Var& fn = vars[f.var];
    string callText = "call " + fn.name + ", " + to_string(args.size());
    if (fn.type == "void") {
        emit(callText);
        return rvalue("", "void");
    }
    string t = newTemp(fn.type);
    emit(t + " = " + callText);
    return rvalue(t, fn.type);
}

static Operand applyPostfix(Operand v, int tail) {
    while (!isEmpty(tail)) {
        string s = sym(kid(tail, 0));
        if (s == "LB") {
            v = applyIndex(v, kid(tail, 1));
            tail = kid(tail, 3);
        } else if (s == "LP") {
            v = call(v, kid(tail, 1));
            tail = kid(tail, 3);
        } else {
            v = step(v, s == "INC" ? "+" : "-", true);
            tail = kid(tail, 1);
        }
    }
    return v;
}

static Operand genPrimary(int n) {
    const Token& t = tok(kid(n, 0));
    if (t.type == "INT_LIT") return rvalue(t.lexeme, "int");
    if (t.type == "FLOAT_LIT") return rvalue(t.lexeme, "double");
    if (t.type == "CHAR_LIT") return rvalue(t.lexeme, "char");
    if (t.type == "STRING_LIT") return rvalue(t.lexeme, "string");

    int k = lookup(t.lexeme);
    Operand v = rvalue(vars[k].name, vars[k].type);
    v.dims = vars[k].dims;
    v.var = k;
    return v;
}

// naap does not run its operand, so its code is thrown away
static Operand genNaap(int arg) {
    if (sym(arg) == "type_spec") return rvalue(to_string(sizeOf(typeOf(arg))), "int");

    int mark = code.size(), oldTemps = temps, oldLabels = labels;
    Operand v = gen(arg);
    code.resize(mark);
    temps = oldTemps;
    labels = oldLabels;

    int size = sizeOf(v.type);
    for (int i = 0; i < (int)v.dims.size(); i++) size = v.dims[i] < 0 ? 8 : size * v.dims[i];
    return rvalue(to_string(size), "int");
}

static Operand genUnary(int n) {
    int first = kid(n, 0);
    string s = sym(first);

    if (s == "primary") return applyPostfix(genPrimary(first), kid(n, 1));
    if (s == "NAAP") return genNaap(kid(kid(n, 2), 0));
    if (s == "INC" || s == "DEC") return step(gen(kid(n, 1)), s == "INC" ? "+" : "-", false);

    if (s == "LP") {
        int paren = kid(n, 1);
        if (sym(kid(paren, 0)) != "type_spec") return applyPostfix(gen(kid(paren, 0)), kid(paren, 2));
        string type = typeOf(kid(paren, 0));
        string a = load(gen(kid(paren, 2)));
        string t = newTemp(type);
        emit(t + " = (" + type + ") " + a);
        return rvalue(t, type);
    }

    Operand v = gen(kid(n, 1));
    string a = load(v);
    if (s == "PLUS") return rvalue(a, wider(v.type, "int"));
    if (s == "MINUS") {
        string t = newTemp(wider(v.type, "int"));
        emit(t + " = -" + a);
        return rvalue(t, wider(v.type, "int"));
    }
    string t = newTemp("int");
    emit(t + " = !" + a);
    return rvalue(t, "int");
}

// aur and ya stop as soon as the answer is known
static Operand genLogic(int n, bool isOr) {
    Operand left = gen(kid(n, 0));
    int tail = kid(n, 1);
    if (isEmpty(tail)) return left;

    string a = load(left);
    string t = newTemp("int");
    string end = newLabel();
    string jump = isOr ? "if " : "ifFalse ";
    emit(t + " = " + (isOr ? "1" : "0"));
    emit(jump + a + " goto " + end);
    for (; !isEmpty(tail); tail = kid(tail, 2)) {
        string b = load(gen(kid(tail, 1)));
        emit(jump + b + " goto " + end);
    }
    emit(t + " = " + (isOr ? "0" : "1"));
    place(end);
    return rvalue(t, "int");
}

static Operand genChain(int n) {
    string s = sym(n);
    if (s == "or_expr" || s == "and_expr") return genLogic(n, s == "or_expr");

    Operand left = gen(kid(n, 0));
    for (int tail = kid(n, 1); !isEmpty(tail); tail = kid(tail, 2)) {
        int op = kid(tail, 0);
        if (tree[op].token < 0) op = kid(op, 0);
        string a = load(left);
        Operand right = gen(kid(tail, 1));
        string b = load(right);
        bool math = s == "add_expr" || s == "mul_expr";
        string type = math ? wider(left.type, right.type) : "int";
        string t = newTemp(type);
        emit(t + " = " + a + " " + opText(sym(op)) + " " + b);
        left = rvalue(t, type);
    }
    return left;
}

static Operand genAssign(int n) {
    Operand left = gen(kid(n, 0));
    int tail = kid(n, 1);
    if (isEmpty(tail)) return left;

    string op = sym(kid(kid(tail, 0), 0));
    string r = load(gen(kid(tail, 1)));
    if (op == "ASSIGN") {
        store(left, r);
    } else {
        string old = load(left);
        string t = newTemp(left.type);
        emit(t + " = " + old + " " + opText(op) + " " + r);
        store(left, t);
    }
    return left;
}

static Operand gen(int n) {
    string s = sym(n);
    if (s == "expr") return genAssign(n);
    if (s == "unary_expr") return genUnary(n);
    return genChain(n);
}

// ---------- declarations ----------

static string charLiteral(const string& c) {
    if (c == "'") return "'\\''";
    return "'" + c + "'";
}

static void genString(const Var& v, const string& lexeme, int offset) {
    int pos = offset;
    for (int i = 1; i + 1 < (int)lexeme.size(); i++) {
        string c(1, lexeme[i]);
        if (lexeme[i] == '\\') c += lexeme[++i];
        if (c == "\\\"") c = "\"";
        emit(v.name + "[" + to_string(pos++) + "] = " + charLiteral(c));
    }
    if (pos < offset + v.dims.back()) emit(v.name + "[" + to_string(pos) + "] = '\\0'");
}

static void genInit(const Var& v, int n, int offset, int level) {
    if (sym(kid(n, 0)) == "expr") {
        Operand x = gen(kid(n, 0));
        if (v.dims.empty()) emit(v.name + " = " + load(x));
        else if (x.type == "string") genString(v, x.addr, offset);
        else emit(v.name + "[" + to_string(offset) + "] = " + load(x));
        return;
    }

    int stride = 1;
    for (int k = level + 1; k < (int)v.dims.size(); k++) stride *= v.dims[k];
    int list = kid(n, 1);
    int item = kid(list, 0);
    int more = kid(list, 1);
    for (int k = 0; ; k++) {
        bool nested = sym(kid(item, 0)) != "expr";
        genInit(v, item, offset + (nested ? k * stride : k), level + 1);
        if (isEmpty(more)) break;
        item = kid(more, 1);
        more = kid(more, 2);
    }
}

static void genDecl(int idNode, int dimsNode, int init, const string& type) {
    vector<int> dims;
    for (int n = dimsNode; !isEmpty(n); n = kid(n, 3)) dims.push_back(stoi(tok(kid(n, 1)).lexeme));
    int k = declare(tok(idNode).lexeme, type, dims, false);
    if (!isEmpty(init)) genInit(vars[k], kid(init, 1), 0, 0);
}

static void genDeclMore(int more, const string& type) {
    for (; !isEmpty(more); more = kid(more, 2)) {
        int d = kid(more, 1);
        genDecl(kid(d, 0), kid(d, 1), kid(d, 2), type);
    }
}

static void genDeclList(int list, const string& type) {
    int d = kid(list, 0);
    genDecl(kid(d, 0), kid(d, 1), kid(d, 2), type);
    genDeclMore(kid(list, 1), type);
}

static void genDeclCore(int n) {
    genDeclList(kid(n, 2), typeOf(kid(n, 1)));
}

// ---------- statements ----------

static void genCondJump(int expr, const string& label) {
    emit("ifFalse " + load(gen(expr)) + " goto " + label);
}

static void genLoopBody(int body, const string& breakLabel, const string& continueLabel) {
    breakLabels.push_back(breakLabel);
    continueLabels.push_back(continueLabel);
    genStmt(body);
    breakLabels.pop_back();
    continueLabels.pop_back();
}

static string caseText(int label) {
    if (sym(kid(label, 0)) == "MINUS") return "-" + tok(kid(label, 1)).lexeme;
    return tok(kid(label, 0)).lexeme;
}

static void genSwitch(int s) {
    string value = load(gen(kid(s, 2)));
    string end = newLabel();
    string fallback = end;
    vector<int> bodies;
    vector<string> targets;

    for (int list = kid(s, 5); !isEmpty(list); list = kid(list, 1)) {
        int c = kid(list, 0);
        string label = newLabel();
        if (sym(kid(c, 0)) == "SURAT") {
            string t = newTemp("int");
            emit(t + " = " + value + " == " + caseText(kid(c, 1)));
            emit("if " + t + " goto " + label);
            bodies.push_back(kid(c, 3));
        } else {
            fallback = label;
            bodies.push_back(kid(c, 2));
        }
        targets.push_back(label);
    }
    emit("goto " + fallback);

    breakLabels.push_back(end);
    for (int i = 0; i < (int)bodies.size(); i++) {
        place(targets[i]);
        for (int n = bodies[i]; !isEmpty(n); n = kid(n, 1)) genStmt(kid(n, 0));
    }
    breakLabels.pop_back();
    place(end);
}

static void genStmt(int n) {
    int s = kid(n, 0);
    string k = sym(s);

    if (k == "block") {
        genBlock(s);
    } else if (k == "expr_stmt") {
        if (sym(kid(s, 0)) == "expr") gen(kid(s, 0));
    } else if (k == "agar_stmt") {
        string other = newLabel();
        genCondJump(kid(s, 2), other);
        genStmt(kid(s, 4));
        int elsePart = kid(s, 5);
        if (isEmpty(elsePart)) {
            place(other);
        } else {
            string end = newLabel();
            emit("goto " + end);
            place(other);
            genStmt(kid(elsePart, 1));
            place(end);
        }
    } else if (k == "jabtak_stmt") {
        string start = newLabel(), end = newLabel();
        place(start);
        genCondJump(kid(s, 2), end);
        genLoopBody(kid(s, 4), end, start);
        emit("goto " + start);
        place(end);
    } else if (k == "karo_stmt") {
        string start = newLabel(), next = newLabel(), end = newLabel();
        place(start);
        genLoopBody(kid(s, 1), end, next);
        place(next);
        emit("if " + load(gen(kid(s, 4))) + " goto " + start);
        place(end);
    } else if (k == "dohrao_stmt") {
        scopes.push_back(map<string, int>());
        int init = kid(s, 2);
        if (!isEmpty(init)) {
            if (sym(kid(init, 0)) == "decl_core") genDeclCore(kid(init, 0));
            else gen(kid(init, 0));
        }
        string start = newLabel(), next = newLabel(), end = newLabel();
        place(start);
        if (!isEmpty(kid(s, 4))) genCondJump(kid(kid(s, 4), 0), end);
        genLoopBody(kid(s, 8), end, next);
        place(next);
        if (!isEmpty(kid(s, 6))) gen(kid(kid(s, 6), 0));
        emit("goto " + start);
        place(end);
        scopes.pop_back();
    } else if (k == "chuno_stmt") {
        genSwitch(s);
    } else if (k == "ruko_stmt") {
        emit("goto " + breakLabels.back());
    } else if (k == "jari_stmt") {
        emit("goto " + continueLabels.back());
    } else if (k == "wapas_stmt") {
        int tail = kid(s, 1);
        if (sym(kid(tail, 0)) == "expr") emit("return " + load(gen(kid(tail, 0))));
        else emit("return");
    } else if (k == "dikhao_stmt") {
        int list = kid(s, 2);
        emit("print " + load(gen(kid(list, 0))));
        for (int more = kid(list, 1); !isEmpty(more); more = kid(more, 2)) emit("print " + load(gen(kid(more, 1))));
    } else if (k == "parho_stmt") {
        int list = kid(s, 2);
        int lv = kid(list, 0);
        int more = kid(list, 1);
        while (true) {
            Operand v = applyPostfix(genPrimary(lv), kid(lv, 1));
            if (v.index.empty()) {
                emit("read " + v.addr);
            } else {
                string t = newTemp(v.type);
                emit("read " + t);
                store(v, t);
            }
            if (isEmpty(more)) break;
            lv = kid(more, 1);
            more = kid(more, 2);
        }
    }
}

static void genBlock(int n) {
    scopes.push_back(map<string, int>());
    for (int items = kid(n, 1); !isEmpty(items); items = kid(items, 1)) {
        int item = kid(kid(items, 0), 0);
        if (sym(item) == "var_decl") genDeclCore(kid(item, 0));
        else genStmt(item);
    }
    scopes.pop_back();
}

// ---------- functions and program ----------

static void genFunction(const string& type, int idNode, int tail) {
    string name = tok(idNode).lexeme;
    if (!scopes[0].count(name)) declare(name, type, vector<int>(), true);

    int body = kid(kid(tail, 3), 0);
    if (sym(body) != "block") return;

    used = globalNames;
    funcName = name;
    scopes.push_back(map<string, int>());
    string params;
    int list = kid(tail, 1);
    if (!isEmpty(list)) {
        int p = kid(list, 0);
        int more = kid(list, 1);
        while (true) {
            vector<int> dims;
            if (!isEmpty(kid(p, 2))) dims.push_back(-1);
            int k = declare(tok(kid(p, 1)).lexeme, typeOf(kid(p, 0)), dims, false);
            params += (params.empty() ? "" : ", ") + vars[k].name;
            if (isEmpty(more)) break;
            p = kid(more, 1);
            more = kid(more, 2);
        }
    }

    code.push_back("");
    code.push_back("func " + name + "(" + params + "):");
    genBlock(body);
    emit("end_func");
    scopes.pop_back();
    used = globalNames;
    funcName = "";
}

// global variables are set up first, before any funcName runs
vector<string> runCodegen(const vector<Node>& parseTree, const vector<Token>& tokens) {
    tree = parseTree;
    toks = tokens;
    code.clear();
    vars.clear();
    scopes.assign(1, map<string, int>());
    used.clear();
    globalNames.clear();
    temps = 0;
    types.clear();
    funcName = "";
    labels = 0;

    vector<string> globals;
    for (int list = kid(0, 0); !isEmpty(list); list = kid(list, 1)) {
        int n = kid(list, 0);
        int mark = code.size();
        if (sym(kid(n, 0)) == "PAKKA") {
            genDeclList(kid(n, 2), typeOf(kid(n, 1)));
        } else if (sym(kid(kid(n, 2), 0)) == "LP") {
            genFunction(typeOf(kid(n, 0)), kid(n, 1), kid(n, 2));
            continue;
        } else {
            int tail = kid(n, 2);
            genDecl(kid(n, 1), kid(tail, 0), kid(tail, 1), typeOf(kid(n, 0)));
            genDeclMore(kid(tail, 2), typeOf(kid(n, 0)));
        }
        globals.insert(globals.end(), code.begin() + mark, code.end());
        code.resize(mark);
    }

    if (!globals.empty()) {
        globals.insert(globals.begin(), "globals:");
        code.insert(code.begin(), globals.begin(), globals.end());
    } else if (!code.empty()) {
        code.erase(code.begin());
    }
    return code;
}

map<string, map<string, string> > codeTypes() {
    return types;
}
