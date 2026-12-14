#include "exegen.h"
#include <cctype>
#include <cstdlib>
#include <set>

static map<string, map<string, string> > types;
static string funcName;
static set<string> params;
static vector<string> args;

static bool startsWith(const string& s, const string& prefix) {
    return s.compare(0, prefix.size(), prefix) == 0;
}

static bool isTypeName(const string& w) {
    return w == "int" || w == "float" || w == "double" || w == "char" || w == "void";
}

// every name gets a v_ prefix so it never clashes with a C keyword or library function
static string rename(const string& s) {
    string out;
    size_t i = 0;
    while (i < s.size()) {
        char c = s[i];
        size_t j = i + 1;
        if (c == '\'' || c == '"') {
            while (s[j] != c) j += s[j] == '\\' ? 2 : 1;
            out += s.substr(i, ++j - i);
        } else if (isalnum(c) || c == '_') {
            while (j < s.size() && (isalnum(s[j]) || s[j] == '_' || s[j] == '.')) j++;
            string w = s.substr(i, j - i);
            out += isdigit(c) || isTypeName(w) ? w : "v_" + w;
        } else {
            out += c;
        }
        i = j;
    }
    return out;
}

static string typeOfName(const string& name) {
    return types[funcName].count(name) ? types[funcName][name] : types[""][name];
}

// int, double, char or string, used to pick the print and read functions
static string kindOf(const string& x) {
    if (x[0] == '"') return "string";
    if (x[0] == '\'') return "char";
    if (isdigit(x[0]) || x[0] == '-') return x.find('.') == string::npos ? "int" : "double";

    string type = typeOfName(x.substr(0, x.find('[')));
    bool array = type.find('[') != string::npos && x.find('[') == string::npos;
    type = type.substr(0, type.find('['));
    if (array) return "string";
    if (type == "float") return "double";
    return type;
}

// int a[6] stays an array, int a[] becomes a pointer
static string declare(const string& type, const string& name) {
    size_t b = type.find('[');
    if (b == string::npos) return type + " " + name;
    if (type[b + 1] == ']') return type.substr(0, b) + "* " + name;
    return type.substr(0, b) + " " + name + type.substr(b);
}

// func f(a, b): becomes int v_f(int v_a, double v_b)
static string header(const string& line) {
    size_t open = line.find('(');
    funcName = line.substr(5, open - 5);
    params.clear();

    string list;
    string rest = line.substr(open + 1, line.size() - open - 3);
    while (!rest.empty()) {
        size_t comma = rest.find(", ");
        string p = rest.substr(0, comma);
        params.insert(p);
        list += (list.empty() ? "" : ", ") + declare(typeOfName(p), "v_" + p);
        rest = comma == string::npos ? "" : rest.substr(comma + 2);
    }
    string type = types[""][funcName];
    return type.substr(0, type.size() - 2) + " v_" + funcName + "(" + (list.empty() ? "void" : list) + ")";
}

// the last n params are the arguments of this call
static string callText(const string& s) {
    size_t comma = s.find(',');
    int n = atoi(s.substr(comma + 1).c_str());
    string list;
    for (int i = (int)args.size() - n; i < (int)args.size(); i++) list += (list.empty() ? "" : ", ") + args[i];
    args.resize(args.size() - n);
    return "v_" + s.substr(0, comma) + "(" + list + ")";
}

static string translate(const string& s) {
    if (startsWith(s, "goto ")) return s + ";";
    if (startsWith(s, "if ") || startsWith(s, "ifFalse ")) {
        size_t space = s.find(' ');
        size_t jump = s.rfind(" goto ");
        string cond = rename(s.substr(space + 1, jump - space - 1));
        return "if (" + string(s[2] == 'F' ? "!" : "") + cond + ")" + s.substr(jump) + ";";
    }
    if (s == "return") return "return;";
    if (startsWith(s, "return ")) return "return " + rename(s.substr(7)) + ";";
    if (startsWith(s, "print ")) return "c2_print_" + kindOf(s.substr(6)) + "(" + rename(s.substr(6)) + ");";
    if (startsWith(s, "read ")) return rename(s.substr(5)) + " = c2_read_" + kindOf(s.substr(5)) + "();";
    if (startsWith(s, "call ")) return callText(s.substr(5)) + ";";

    size_t eq = s.find(" = ");
    string right = s.substr(eq + 3);
    right = startsWith(right, "call ") ? callText(right.substr(5)) : rename(right);
    return rename(s.substr(0, eq)) + " = " + right + ";";
}

vector<string> runExegen(const vector<string>& code, const map<string, map<string, string> >& nameTypes) {
    types = nameTypes;
    args.clear();
    vector<string> out;
    out.push_back("void c2_print_int(int x);");
    out.push_back("void c2_print_double(double x);");
    out.push_back("void c2_print_char(char x);");
    out.push_back("void c2_print_string(const char* x);");
    out.push_back("int c2_read_int(void);");
    out.push_back("double c2_read_double(void);");
    out.push_back("char c2_read_char(void);");
    out.push_back("");

    map<string, string>& globals = types[""];
    for (map<string, string>::iterator it = globals.begin(); it != globals.end(); ++it) {
        if (it->second[it->second.size() - 1] != ')') out.push_back(declare(it->second, "v_" + it->first) + ";");
    }
    for (int i = 0; i < (int)code.size(); i++) {
        if (startsWith(code[i], "func ")) out.push_back(header(code[i]) + ";");
    }

    funcName = "";
    out.push_back("");
    out.push_back("void c2_globals(void) {");
    for (int i = 0; i < (int)code.size(); i++) {
        string line = code[i];
        if (line.empty() || line == "globals:") continue;

        if (startsWith(line, "func ")) {
            out.push_back(funcName.empty() ? "}" : "");
            out.push_back(header(line) + " {");
            map<string, string>& locals = types[funcName];
            for (map<string, string>::iterator it = locals.begin(); it != locals.end(); ++it) {
                if (!params.count(it->first)) out.push_back("    " + declare(it->second, "v_" + it->first) + ";");
            }
        } else if (line == "    end_func") {
            out.push_back("}");
        } else if (line[0] != ' ') {
            out.push_back(line + ";");
        } else if (startsWith(line, "    param ")) {
            args.push_back(rename(line.substr(10)));
        } else {
            out.push_back("    " + translate(line.substr(4)));
        }
    }

    out.push_back("");
    out.push_back("int main(void) {");
    out.push_back("    c2_globals();");
    out.push_back("    return v_asal();");
    out.push_back("}");
    return out;
}

bool buildObject() {
    return system("cc -w -c program.c -o program.o") == 0;
}
