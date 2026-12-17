
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <unordered_map>
#include <variant>
#include <stdexcept>
#include <cmath>
#include <cstdlib>

#ifdef _WIN32
#include <windows.h>
#endif

using namespace std;

using Value = variant<monostate, double, string, bool>;

struct Token {
    string text;
    int line;
};

static string valueToString(const Value& v) {
    if (holds_alternative<monostate>(v)) return "пусто";
    if (holds_alternative<string>(v)) return get<string>(v);
    if (holds_alternative<bool>(v)) return get<bool>(v) ? "да" : "нет";

    double n = get<double>(v);
    if (n == floor(n)) return to_string((long long)n);

    ostringstream out;
    out << n;
    return out.str();
}

static double toNumber(const Value& v) {
    if (holds_alternative<double>(v)) return get<double>(v);
    if (holds_alternative<bool>(v)) return get<bool>(v) ? 1.0 : 0.0;
    if (holds_alternative<string>(v)) {
        try {
            return stod(get<string>(v));
        } catch (...) {
            throw runtime_error("строку нельзя преобразовать в число");
        }
    }
    return 0.0;
}

static bool truthy(const Value& v) {
    if (holds_alternative<monostate>(v)) return false;
    if (holds_alternative<bool>(v)) return get<bool>(v);
    if (holds_alternative<double>(v)) return get<double>(v) != 0;
    if (holds_alternative<string>(v)) return !get<string>(v).empty();
    return false;
}

class Interpreter {
    vector<Token> tokens;
    size_t pos = 0;
    unordered_map<string, Value> variables;
    int currentLine = 1;

    const Token& peek(size_t offset = 0) const {
        static Token endToken{"", 1};
        if (pos + offset >= tokens.size()) return endToken;
        return tokens[pos + offset];
    }

    bool check(const string& s) const {
        return peek().text == s;
    }

    bool match(const string& s) {
        if (check(s)) {
            currentLine = peek().line;
            ++pos;
            return true;
        }
        return false;
    }

    Token consume() {
        Token t = peek();
        if (pos < tokens.size()) ++pos;
        currentLine = t.line;
        return t;
    }

    [[noreturn]] void error(const string& message) const {
        throw runtime_error("строка " + to_string(currentLine) + ": " + message);
    }

    void skipNewlines() {
        while (match("\n") || match(";")) {}
    }

    bool atEnd() const {
        return peek().text.empty();
    }

    static bool isIdentifierStart(unsigned char c) {
        return isalpha(c) || c == '_' || c >= 128;
    }

    static bool isIdentifierPart(unsigned char c) {
        return isalnum(c) || c == '_' || c >= 128;
    }

    void tokenize(const string& source) {
        tokens.clear();
        int line = 1;

        for (size_t i = 0; i < source.size();) {
            unsigned char c = static_cast<unsigned char>(source[i]);

            if (c == ' ' || c == '\t' || c == '\r') {
                ++i;
                continue;
            }

            if (c == '\n') {
                tokens.push_back({"\n", line});
                ++line;
                ++i;
                continue;
            }

            if (c == '#' || (c == '/' && i + 1 < source.size() && source[i + 1] == '/')) {
                while (i < source.size() && source[i] != '\n') ++i;
                continue;
            }

            if (c == '"' || c == '\'') {
                char quote = static_cast<char>(c);
                int startLine = line;
                ++i;
                string value;
                bool closed = false;

                while (i < source.size()) {
                    char ch = source[i++];

                    if (ch == quote) {
                        closed = true;
                        break;
                    }

                    if (ch == '\n') {
                        ++line;
                        value += '\n';
                        continue;
                    }

                    if (ch == '\\' && i < source.size()) {
                        char escaped = source[i++];
                        if (escaped == 'n') value += '\n';
                        else if (escaped == 't') value += '\t';
                        else if (escaped == 'r') value += '\r';
                        else value += escaped;
                    } else {
                        value += ch;
                    }
                }

                if (!closed) {
                    currentLine = startLine;
                    error("незакрытая строка");
                }

                tokens.push_back({"\"" + value, startLine});
                continue;
            }

            if (isdigit(c) || (c == '.' && i + 1 < source.size() && isdigit((unsigned char)source[i + 1]))) {
                size_t start = i++;
                while (i < source.size() &&
                       (isdigit((unsigned char)source[i]) || source[i] == '.')) ++i;
                tokens.push_back({source.substr(start, i - start), line});
                continue;
            }

            if (isIdentifierStart(c)) {
                size_t start = i++;
                while (i < source.size() && isIdentifierPart((unsigned char)source[i])) ++i;
                tokens.push_back({source.substr(start, i - start), line});
                continue;
            }

            string op(1, static_cast<char>(c));
            if (i + 1 < source.size()) {
                string two = source.substr(i, 2);
                if (two == "==" || two == "!=" || two == "<=" ||
                    two == ">=" || two == "&&" || two == "||") {
                    op = two;
                    ++i;
                }
            }

            tokens.push_back({op, line});
            ++i;
        }

        tokens.push_back({"", line});
        pos = 0;
    }

    Value primary() {
        if (match("(")) {
            Value v = expression();
            if (!match(")")) error("ожидалась ')'");
            return v;
        }

        if (match("-")) return -toNumber(primary());
        if (match("не") || match("!")) return !truthy(primary());

        Token t = consume();

        if (t.text.empty()) error("ожидалось выражение");

        if (t.text[0] == '"') return t.text.substr(1);

        if (isdigit((unsigned char)t.text[0]) ||
            (t.text.size() > 1 && t.text[0] == '.' && isdigit((unsigned char)t.text[1]))) {
            try {
                return stod(t.text);
            } catch (...) {
                error("неверное число");
            }
        }

        if (t.text == "да" || t.text == "true") return true;
        if (t.text == "нет" || t.text == "false") return false;
        if (t.text == "пусто" || t.text == "null") return monostate{};

        auto it = variables.find(t.text);
        if (it == variables.end()) error("неизвестная переменная: " + t.text);
        return it->second;
    }

    Value multiply() {
        Value left = primary();

        while (check("*") || check("/") || check("%")) {
            string op = consume().text;
            Value right = primary();
            double a = toNumber(left);
            double b = toNumber(right);

            if ((op == "/" || op == "%") && b == 0)
                error("деление на ноль");

            if (op == "*") left = a * b;
            else if (op == "/") left = a / b;
            else left = fmod(a, b);
        }

        return left;
    }

    Value addition() {
        Value left = multiply();

        while (check("+") || check("-")) {
            string op = consume().text;
            Value right = multiply();

            if (op == "+") {
                if (holds_alternative<string>(left) || holds_alternative<string>(right))
                    left = valueToString(left) + valueToString(right);
                else
                    left = toNumber(left) + toNumber(right);
            } else {
                left = toNumber(left) - toNumber(right);
            }
        }

        return left;
    }

    Value comparison() {
        Value left = addition();

        while (check("<") || check(">") || check("<=") || check(">=")) {
            string op = consume().text;
            Value right = addition();

            if (holds_alternative<string>(left) && holds_alternative<string>(right)) {
                string a = get<string>(left);
                string b = get<string>(right);
                if (op == "<") left = a < b;
                else if (op == ">") left = a > b;
                else if (op == "<=") left = a <= b;
                else left = a >= b;
            } else {
                double a = toNumber(left), b = toNumber(right);
                if (op == "<") left = a < b;
                else if (op == ">") left = a > b;
                else if (op == "<=") left = a <= b;
                else left = a >= b;
            }
        }

        return left;
    }

    Value equality() {
        Value left = comparison();

        while (check("==") || check("!=")) {
            string op = consume().text;
            Value right = comparison();
            bool equal;

            if (left.index() == right.index()) {
                if (holds_alternative<monostate>(left)) equal = true;
                else if (holds_alternative<double>(left))
                    equal = get<double>(left) == get<double>(right);
                else if (holds_alternative<string>(left))
                    equal = get<string>(left) == get<string>(right);
                else equal = get<bool>(left) == get<bool>(right);
            } else {
                equal = valueToString(left) == valueToString(right);
            }

            left = (op == "==") ? equal : !equal;
        }

        return left;
    }

    Value logicalAnd() {
        Value left = equality();

        while (check("и") || check("&&")) {
            consume();
            Value right = equality();
            left = truthy(left) && truthy(right);
        }

        return left;
    }

    Value expression() {
        Value left = logicalAnd();

        while (check("или") || check("||")) {
            consume();
            Value right = logicalAnd();
            left = truthy(left) || truthy(right);
        }

        return left;
    }

    size_t findBlockEnd(size_t start) {
        int depth = 1;

        for (size_t i = start; i < tokens.size(); ++i) {
            if (tokens[i].text == "{") ++depth;
            else if (tokens[i].text == "}") {
                --depth;
                if (depth == 0) return i;
            }
        }

        currentLine = peek().line;
        error("не найдена закрывающая '}'");
    }

    pair<size_t, size_t> readBlock() {
        if (!match("{")) error("ожидалась '{'");

        size_t start = pos;
        size_t end = findBlockEnd(start);
        pos = end + 1;
        return {start, end};
    }

    void executeRange(size_t start, size_t end) {
        size_t oldPos = pos;
        pos = start;

        while (pos < end) {
            skipNewlines();
            if (pos >= end) break;
            statement();
        }

        pos = oldPos;
    }

    Value evaluateRange(size_t start, size_t end) {
        size_t oldPos = pos;
        pos = start;
        Value result = expression();

        if (pos != end) {
            currentLine = peek().line;
            error("лишний текст в выражении");
        }

        pos = oldPos;
        return result;
    }

    void statement() {
        skipNewlines();
        if (atEnd() || check("}")) return;

        if (match("пиши")) {
            do {
                cout << valueToString(expression());
                if (check(",")) {
                    consume();
                    cout << " ";
                } else {
                    break;
                }
            } while (true);

            cout << '\n';
            return;
        }

        if (match("спроси")) {
            Token name = consume();
            if (name.text.empty() || !isIdentifierStart((unsigned char)name.text[0]))
                error("после 'спроси' укажи имя переменной");

            if (check("\"")) {
                cout << get<string>(primary());
            }

            string input;
            if (!getline(cin, input)) input.clear();
            variables[name.text] = input;
            return;
        }

        if (match("если")) {
            size_t conditionStart = pos;
            expression();
            size_t conditionEnd = pos;

            auto yesBlock = readBlock();

            skipNewlines();
            pair<size_t, size_t> noBlock{0, 0};
            bool hasElse = false;

            if (match("иначе")) {
                skipNewlines();
                noBlock = readBlock();
                hasElse = true;
            }

            bool result = truthy(evaluateRange(conditionStart, conditionEnd));

            if (result) executeRange(yesBlock.first, yesBlock.second);
            else if (hasElse) executeRange(noBlock.first, noBlock.second);

            return;
        }

        if (match("пока")) {
            size_t conditionStart = pos;
            expression();
            size_t conditionEnd = pos;

            auto body = readBlock();
            int iterations = 0;

            while (truthy(evaluateRange(conditionStart, conditionEnd))) {
                if (++iterations > 100000)
                    error("превышен лимит 100000 повторений цикла");

                executeRange(body.first, body.second);
            }

            return;
        }

        if (match("пусть")) {
            Token name = consume();
            if (name.text.empty() || !isIdentifierStart((unsigned char)name.text[0]))
                error("ожидалось имя переменной");

            if (!match("=")) error("ожидался '=' после имени переменной");
            variables[name.text] = expression();
            return;
        }

        if (!peek().text.empty() &&
            isIdentifierStart((unsigned char)peek().text[0]) &&
            peek(1).text == "=") {
            string name = consume().text;
            consume();
            variables[name] = expression();
            return;
        }

        error("неизвестная команда: " + peek().text);
    }

public:
    void run(const string& source) {
        tokenize(source);

        try {
            while (!atEnd()) {
                skipNewlines();
                if (atEnd()) break;
                statement();
            }
        } catch (const exception& e) {
            cerr << "\nОшибка MONTE: " << e.what() << '\n';
            throw;
        }
    }
};

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    cout << "MONTE v0.2\n";

    string filename;

    if (argc >= 2) {
        if (string(argv[1]) == "запуск" && argc >= 3)
            filename = argv[2];
        else
            filename = argv[1];
    }

    if (filename.empty()) {
        cout << "Использование: monte запуск файл.mtx\n";
        return 1;
    }

    ifstream file(filename, ios::binary);
    if (!file) {
        cerr << "Ошибка MONTE: не удалось открыть файл: " << filename << '\n';
        return 1;
    }

    string source((istreambuf_iterator<char>(file)), istreambuf_iterator<char>());

    cout << "Запуск программы...\n\n";

    try {
        Interpreter monte;
        monte.run(source);
    } catch (...) {
        cout << "\nПрограмма остановлена из-за ошибки.\n";
        return 1;
    }

    cout << "\nПрограмма завершена.\n";
    return 0;
}
