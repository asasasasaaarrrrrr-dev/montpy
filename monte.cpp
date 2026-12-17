
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <stdexcept>
#include <algorithm>
#include <cctype>

#ifdef _WIN32
#include <windows.h>
#endif

using namespace std;

class Monte {
private:
    map<string, string> variables;
    vector<string> modules;
    bool running = true;

    string trim(string s) {
        size_t a = s.find_first_not_of(" \t\r\n");
        if (a == string::npos) return "";
        size_t b = s.find_last_not_of(" \t\r\n");
        return s.substr(a, b - a + 1);
    }

    bool hasModule(const string& name) {
        return find(modules.begin(), modules.end(), name) != modules.end();
    }

    string value(string s) {
        s = trim(s);

        if (s.size() >= 2 && s.front() == '"' && s.back() == '"')
            return s.substr(1, s.size() - 2);

        if (variables.count(s))
            return variables[s];

        return s;
    }

    void requireModule(const string& name) {
        if (!hasModule(name))
            throw runtime_error("Модуль не подключён: " + name);
    }

    void execute(const string& source) {
        istringstream input(source);
        string line;

        while (running && getline(input, line)) {
            line = trim(line);

            if (line.empty() || line[0] == '#')
                continue;

            if (line.rfind("добавить ", 0) == 0) {
                string module = trim(line.substr(17));

                if (module != "3D" &&
                    module != "Windows" &&
                    module != "Окна" &&
                    module != "Файлы" &&
                    module != "Безопасность") {
                    throw runtime_error("Неизвестный модуль: " + module);
                }

                modules.push_back(module);
                cout << "[MONTE] Модуль подключён: " << module << '\n';
                continue;
            }

            if (line.rfind("пиши ", 0) == 0) {
                cout << value(line.substr(9)) << '\n';
                continue;
            }

            if (line.rfind("пусть ", 0) == 0) {
                string expression = line.substr(9);
                size_t eq = expression.find('=');

                if (eq == string::npos)
                    throw runtime_error("Ожидалось '=' при создании переменной");

                string name = trim(expression.substr(0, eq));
                string val = trim(expression.substr(eq + 1));

                variables[name] = value(val);
                continue;
            }

            if (line.find(" = ") != string::npos) {
                size_t eq = line.find(" = ");
                string name = trim(line.substr(0, eq));
                string val = trim(line.substr(eq + 3));

                variables[name] = value(val);
                continue;
            }

            if (line.rfind("спроси ", 0) == 0) {
                string name = trim(line.substr(12));
                cout << "> ";
                getline(cin, variables[name]);
                continue;
            }

            if (line == "стоп") {
                running = false;
                continue;
            }

            if (line.rfind("окно создать ", 0) == 0) {
                requireModule("Окна");
                string title = value(line.substr(25));

#ifdef _WIN32
                MessageBoxA(nullptr, "Окно MONTE создано",
                            title.c_str(), MB_OK | MB_ICONINFORMATION);
#else
                cout << "[ОКНО] " << title << '\n';
#endif
                continue;
            }

            if (line.rfind("3D сцена создать", 0) == 0) {
                requireModule("3D");
                cout << "[3D] Сцена подготовлена.\n";
                cout << "[3D] Для настоящего рендеринга потребуется графический движок.\n";
                continue;
            }

            if (line.rfind("файл прочитать ", 0) == 0) {
                requireModule("Файлы");
                string path = value(line.substr(27));

                if (path.find("..") != string::npos)
                    throw runtime_error("Выход за пределы проекта запрещён");

                ifstream file(path);
                if (!file)
                    throw runtime_error("Не удалось открыть файл: " + path);

                cout << file.rdbuf();
                continue;
            }

            if (line.rfind("windows информация", 0) == 0) {
                requireModule("Windows");
#ifdef _WIN32
                cout << "Операционная система: Windows\n";
                cout << "Архитектура: "
                     << (sizeof(void*) == 8 ? "64-bit" : "32-bit") << '\n';
#else
                cout << "Windows API недоступен на этой платформе.\n";
#endif
                continue;
            }

            throw runtime_error("Неизвестная команда: " + line);
        }
    }

public:
    void run(const string& filename) {
        ifstream file(filename, ios::binary);

        if (!file)
            throw runtime_error("Не удалось открыть файл: " + filename);

        stringstream buffer;
        buffer << file.rdbuf();

        cout << "MONTE v0.3\n";
        cout << "Запуск программы...\n\n";

        execute(buffer.str());

        cout << "\nПрограмма завершена.\n";
    }
};

int main(int argc, char* argv[]) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    if (argc < 2) {
        cout << "MONTE v0.3\n";
        cout << "Использование: monte.exe файл.mtx\n";
        return 0;
    }

    try {
        Monte monte;
        monte.run(argv[1]);
    }
    catch (const exception& e) {
        cerr << "\nОшибка MONTE: " << e.what() << '\n';
        return 1;
    }

    return 0;
}
