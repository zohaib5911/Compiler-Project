#include "optimize.h"
#include <map>
#include <set>

// labels and headers have no parts, instructions are split into words
struct Line {
    bool isCode;
    string text;
    vector<string> p;
};

static vector<Line> lines;
static map<string, int> uses;
static map<string, int> defs;

static bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

static bool isWordChar(char c) {
    return isDigit(c) || c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static bool isTemp(const string& s) {
    if (s.size() < 2 || s[0] != 't') return false;
    for (int i = 1; i < (int)s.size(); i++) {
        if (!isDigit(s[i])) return false;
    }
    return true;
}

static bool isInt(const string& s) {
    int start = s.size() > 1 && s[0] == '-' ? 1 : 0;
    if (start == (int)s.size()) return false;
    for (int i = start; i < (int)s.size(); i++) {
        if (!isDigit(s[i])) return false;
    }
    return true;
}

static bool isLiteral(const string& s) {
    return isDigit(s[0]) || s[0] == '\'' || (s[0] == '-' && s.size() > 1 && isDigit(s[1]));
}

// a literal or a plain name, something that can sit anywhere an operand can
static bool isSimple(const string& s) {
    if (isLiteral(s)) return true;
    for (int i = 0; i < (int)s.size(); i++) {
        if (!isWordChar(s[i])) return false;
    }
    return true;
}

static bool isAssign(const Line& l) {
    return l.isCode && l.p.size() >= 3 && l.p[1] == "=";
}

static bool hasCall(const Line& l) {
    for (int i = 0; i < (int)l.p.size(); i++) {
        if (l.p[i] == "call") return true;
    }
    return false;
}

// splits on spaces but keeps quoted text in one piece
static vector<string> split(const string& text) {
    vector<string> parts;
    string cur;
    char quote = 0;
    for (int i = 0; i < (int)text.size(); i++) {
        char c = text[i];
        if (quote) {
            cur += c;
            if (c == '\\') cur += text[++i];
            else if (c == quote) quote = 0;
        } else if (c == ' ') {
            if (!cur.empty()) parts.push_back(cur);
            cur = "";
        } else {
            cur += c;
            if (c == '\'' || c == '"') quote = c;
        }
    }
    if (!cur.empty()) parts.push_back(cur);
    return parts;
}

// position of temp t inside a word like t5, -t5, a[t5] or &a[t5]
static size_t findTemp(const string& word, const string& t) {
    if (word.empty() || word[0] == '\'' || word[0] == '"') return string::npos;
    for (size_t k = word.find(t); k != string::npos; k = word.find(t, k + 1)) {
        bool before = k > 0 && isWordChar(word[k - 1]);
        bool after = k + t.size() < word.size() && isWordChar(word[k + t.size()]);
        if (!before && !after) return k;
    }
    return string::npos;
}

static void countTemps() {
    uses.clear();
    defs.clear();
    for (int i = 0; i < (int)lines.size(); i++) {
        const Line& l = lines[i];
        if (!l.isCode) continue;
        int start = 0;
        if (isAssign(l) && isTemp(l.p[0])) {
            defs[l.p[0]]++;
            start = 1;
        } else if (l.p[0] == "read") {
            defs[l.p[1]]++;
            start = 2;
        }
        for (int k = start; k < (int)l.p.size(); k++) {
            const string& w = l.p[k];
            if (w[0] == '\'' || w[0] == '"') continue;
            for (int c = 0; c < (int)w.size(); c++) {
                if (w[c] != 't' || (c > 0 && isWordChar(w[c - 1]))) continue;
                int e = c + 1;
                while (e < (int)w.size() && isDigit(w[e])) e++;
                if (e > c + 1 && (e == (int)w.size() || !isWordChar(w[e]))) uses[w.substr(c, e - c)]++;
                c = e - 1;
            }
        }
    }
}

static void replaceTemp(Line& l, const string& t, const string& value) {
    for (int k = 0; k < (int)l.p.size(); k++) {
        size_t at = findTemp(l.p[k], t);
        if (at != string::npos) l.p[k] = l.p[k].substr(0, at) + value + l.p[k].substr(at + t.size());
    }
}

// ---------- passes ----------

static bool foldLine(Line& l) {
    if (!isAssign(l) || hasCall(l)) return false;
    vector<string>& p = l.p;

    if (p.size() == 5) {
        string a = p[2], op = p[3], b = p[4];
        if (isInt(a) && isInt(b)) {
            long long x = stoll(a), y = stoll(b), r = 0;
            if ((op == "/" || op == "%") && y == 0) return false;
            if (op == "+") r = x + y;
            else if (op == "-") r = x - y;
            else if (op == "*") r = x * y;
            else if (op == "/") r = x / y;
            else if (op == "%") r = x % y;
            else if (op == "<") r = x < y;
            else if (op == ">") r = x > y;
            else if (op == "<=") r = x <= y;
            else if (op == ">=") r = x >= y;
            else if (op == "==") r = x == y;
            else r = x != y;
            p.resize(3);
            p[2] = to_string(r);
            return true;
        }
        if (((op == "+" || op == "-") && b == "0") || ((op == "*" || op == "/") && b == "1")) {
            p.resize(3);
            return true;
        }
        if ((op == "+" && a == "0") || (op == "*" && a == "1")) {
            p.resize(3);
            p[2] = b;
            return true;
        }
    }

    if (p.size() == 3 && (p[2][0] == '-' || p[2][0] == '!') && isInt(p[2].substr(1))) {
        long long x = stoll(p[2].substr(1));
        string r = to_string(p[2][0] == '-' ? -x : !x);
        if (r == p[2]) return false;
        p[2] = r;
        return true;
    }
    return false;
}

static bool foldConstants() {
    bool changed = false;
    for (int i = 0; i < (int)lines.size(); i++) {
        if (foldLine(lines[i])) changed = true;
    }
    return changed;
}

// t = 5 used later becomes 5 at the use
static bool propagateConstants() {
    countTemps();
    for (int i = 0; i < (int)lines.size(); i++) {
        const Line& l = lines[i];
        if (!isAssign(l) || l.p.size() != 3 || !isTemp(l.p[0]) || !isLiteral(l.p[2]) || defs[l.p[0]] != 1) continue;
        string t = l.p[0], value = l.p[2];
        lines.erase(lines.begin() + i);
        for (int j = 0; j < (int)lines.size(); j++) {
            if (lines[j].isCode) replaceTemp(lines[j], t, value);
        }
        return true;
    }
    return false;
}

// a temp used once, right in the next line, is merged into that line
static bool mergeTemps() {
    countTemps();
    for (int i = 0; i + 1 < (int)lines.size(); i++) {
        Line& a = lines[i];
        Line& b = lines[i + 1];
        if (!isAssign(a) || !b.isCode || !isTemp(a.p[0])) continue;
        string t = a.p[0];
        if (defs[t] != 1 || uses[t] != 1) continue;
        bool simple = a.p.size() == 3 && isSimple(a.p[2]);

        if (b.p.size() == 3 && b.p[1] == "=" && b.p[2] == t && (simple || b.p[0].find('[') == string::npos)) {
            string target = b.p[0];
            b.p = a.p;
            b.p[0] = target;
        } else if (simple) {
            replaceTemp(b, t, a.p[2]);
        } else {
            continue;
        }
        lines.erase(lines.begin() + i);
        return true;
    }
    return false;
}

static bool removeDeadTemps() {
    countTemps();
    bool changed = false;
    for (int i = (int)lines.size() - 1; i >= 0; i--) {
        const Line& l = lines[i];
        if (isAssign(l) && isTemp(l.p[0]) && uses[l.p[0]] == 0 && !hasCall(l)) {
            lines.erase(lines.begin() + i);
            changed = true;
        }
    }
    return changed;
}

static bool isLabel(const Line& l) {
    return !l.isCode && l.text.size() > 2 && l.text[0] == 'L' && l.text[l.text.size() - 1] == ':';
}

static bool cleanJumps() {
    bool changed = false;

    for (int i = 0; i < (int)lines.size(); i++) {
        vector<string>& p = lines[i].p;
        if (!lines[i].isCode || p.size() != 4 || (p[0] != "if" && p[0] != "ifFalse") || !isInt(p[1])) continue;
        bool jumps = (stoll(p[1]) != 0) == (p[0] == "if");
        if (jumps) {
            p.erase(p.begin(), p.begin() + 2);
        } else {
            lines.erase(lines.begin() + i);
            i--;
        }
        changed = true;
    }

    for (int i = 0; i < (int)lines.size(); i++) {
        if (!lines[i].isCode || lines[i].p[0] != "goto") continue;
        for (int j = i + 1; j < (int)lines.size() && isLabel(lines[j]); j++) {
            if (lines[j].text == lines[i].p[1] + ":") {
                lines.erase(lines.begin() + i);
                i--;
                changed = true;
                break;
            }
        }
    }

    for (int i = 0; i + 1 < (int)lines.size(); i++) {
        if (!lines[i].isCode || (lines[i].p[0] != "goto" && lines[i].p[0] != "return")) continue;
        while (i + 1 < (int)lines.size() && lines[i + 1].isCode && lines[i + 1].p[0] != "end_func") {
            lines.erase(lines.begin() + i + 1);
            changed = true;
        }
    }

    set<string> targets;
    for (int i = 0; i < (int)lines.size(); i++) {
        if (lines[i].isCode && lines[i].p.size() >= 2 && lines[i].p[lines[i].p.size() - 2] == "goto") {
            targets.insert(lines[i].p.back() + ":");
        }
    }
    for (int i = (int)lines.size() - 1; i >= 0; i--) {
        if (isLabel(lines[i]) && !targets.count(lines[i].text)) {
            lines.erase(lines.begin() + i);
            changed = true;
        }
    }
    return changed;
}

vector<string> optimize(const vector<string>& code) {
    lines.clear();
    for (int i = 0; i < (int)code.size(); i++) {
        Line l;
        l.isCode = code[i].compare(0, 4, "    ") == 0;
        l.text = code[i];
        if (l.isCode) l.p = split(code[i]);
        lines.push_back(l);
    }

    bool changed = true;
    while (changed) {
        changed = foldConstants();
        while (propagateConstants()) changed = true;
        while (mergeTemps()) changed = true;
        if (removeDeadTemps()) changed = true;
        if (cleanJumps()) changed = true;
    }

    vector<string> out;
    for (int i = 0; i < (int)lines.size(); i++) {
        if (!lines[i].isCode) {
            out.push_back(lines[i].text);
            continue;
        }
        string text = "   ";
        for (int k = 0; k < (int)lines[i].p.size(); k++) text += " " + lines[i].p[k];
        out.push_back(text);
    }
    return out;
}
