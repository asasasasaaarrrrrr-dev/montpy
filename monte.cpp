#include <windows.h>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

using namespace std;

static unordered_map<string, string> variables;

static string trim(const string& s) {
    const size_t first = s.find_first_not_of(" \t\r\n");
    if (first == string::npos) return "";
    const size_t last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

static string getValue(string s) {
    s = trim(s);
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"')
        return s.substr(1, s.size() - 2);

    const auto it = variables.find(s);
    if (it != variables.end()) return it->second;
    return s;
}

static bool evaluateCondition(const string& condition) {
    const size_t op = condition.find("==");
    if (op != string::npos) {
        return getValue(condition.substr(0, op)) ==
               getValue(condition.substr(op + 2));
    }

    const size_t ne = condition.find("!=");
    if (ne != string::npos) {
        return getValue(condition.substr(0, ne)) !=
               getValue(condition.substr(ne + 2));
    }

    cerr << "Ошибка MONTE: пока поддерживаются только == и != в условиях.\n";
    return false;
}

static int findBlockEnd(const vector<string>& lines, int start, int end) {
    int depth = 1;
    for (int i = start; i < end; ++i) {
        for (char c : lines[i]) {
            if (c == '{') ++depth;
            else if (c == '}') --depth;
        }
        if (depth == 0) return i;
    }
    return -1;
}

static void execute(const vector<string>& lines, int start, int end) {
    for (int i = start; i < end; ++i) {
        string line = trim(lines[i]);
        if (line.empty() || line[0] == '#') continue;

        if (line.rfind("если ", 0) == 0) {
            const size_t brace = line.find('{');
            if (brace == string::npos) {
                cerr << "Ошибка MONTE, строка " << i + 1
                     << ": после условия ожидалась {\n";
                continue;
            }

            const int blockEnd = findBlockEnd(lines, i + 1, end);
            if (blockEnd == -1) {
                cerr << "Ошибка MONTE, строка " << i + 1
                     << ": блок не закрыт символом }\n";
                return;
            }

            const string condition = trim(line.substr(5, brace - 5));
            int next = blockEnd + 1;
            while (next < end && trim(lines[next]).empty()) ++next;

            int elseEnd = -1;
            bool hasElse = false;
            if (next < end && trim(lines[next]).rfind("иначе", 0) == 0) {
                hasElse = true;
                elseEnd = findBlockEnd(lines, next + 1, end);
                if (elseEnd == -1) {
                    cerr << "Ошибка MONTE, строка " << next + 1
                         << ": блок иначе не закрыт символом }\n";
                    return;
                }
            }

            if (evaluateCondition(condition))
                execute(lines, i + 1, blockEnd);
            else if (hasElse)
                execute(lines, next + 1, elseEnd);

            i = hasElse ? elseEnd : blockEnd;
            continue;
        }

        if (line == "}") continue;
        if (line.rfind("иначе", 0) == 0) continue;

        if (line.rfind("пиши ", 0) == 0) {
            cout << getValue(line.substr(5)) << '\n';
            continue;
        }

        if (line.rfind("спроси ", 0) == 0) {
            const string name = trim(line.substr(7));
            cout << name << ": ";
            string input;
            getline(cin, input);
            variables[name] = input;
            continue;
        }

        if (line.rfind("пусть ", 0) == 0)
            line = trim(line.substr(6));

        const size_t eq = line.find('=');
        if (eq != string::npos &&
            (eq + 1 == line.size() || line[eq + 1] != '=')) {
            const string name = trim(line.substr(0, eq));
            const string val = trim(line.substr(eq + 1));
            if (name.empty()) {
                cerr << "Ошибка MONTE, строка " << i + 1
                     << ": не указано имя переменной\n";
                continue;
            }
            variables[name] = getValue(val);
            continue;
        }

        cerr << "Ошибка MONTE, строка " << i + 1
             << ": неизвестная команда: " << line << '\n';
    }
}

int main(int argc, char* argv[]) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    SetConsoleTitleW(L"MONTE — язык программирования");

    cout << "MONTE v0.1\n";

    if (argc < 2) {
        cout << "Использование: monte запуск файл.мтх\n";
        return 0;
    }

    string filename;
    if (argc >= 3 && string(argv[1]) == "запуск")
        filename = argv[2];
    else
        filename = argv[1];

    ifstream file(filename);
    if (!file) {
        cerr << "Ошибка MONTE: не удалось открыть файл: " << filename << '\n';
        return 1;
    }

    vector<string> lines;
    string line;
    while (getline(file, line)) lines.push_back(line);

    cout << "Запуск программы...\n\n";
    execute(lines, 0, static_cast<int>(lines.size()));
    cout << "\nПрограмма завершена.\n";
    return 0;
}
