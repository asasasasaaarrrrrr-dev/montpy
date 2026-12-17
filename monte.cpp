
// MONTE v0.5 — интерпретатор языка MONTE
// C++17, Windows.
// Переменные, функции, циклы, списки, файлы, изображения, импорт.
//
// Сборка MSYS2 UCRT64:
// g++ monte.cpp -std=c++17 -O2 -Wall -Wextra -static -static-libgcc -static-libstdc++ -o monte.exe -lshell32

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <variant>
#include <filesystem>
#include <stdexcept>
#include <cctype>
#include <cmath>
#include <utility>
#include <cstdint>
#include <set>
#include <algorithm>
#include <limits>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

namespace fs = std::filesystem;

// ============================================================
// ОШИБКИ
// ============================================================

struct MonteError : std::runtime_error {
    int line;

    MonteError(int l, const std::string& message)
        : std::runtime_error(message), line(l) {}
};

static std::string errorText(const MonteError& e) {
    return "MONTE: строка " + std::to_string(e.line) +
           ": " + e.what();
}

// ============================================================
// ЗНАЧЕНИЯ
// ============================================================

struct Value {
    using List = std::vector<Value>;

    std::variant<
        std::monostate,
        double,
        std::string,
        bool,
        std::shared_ptr<List>
    > data;

    Value() : data(std::monostate{}) {}
    Value(double v) : data(v) {}
    Value(int v) : data(static_cast<double>(v)) {}
    Value(bool v) : data(v) {}
    Value(const std::string& v) : data(v) {}
    Value(const char* v) : data(std::string(v)) {}
    Value(List v) : data(std::make_shared<List>(std::move(v))) {}

    bool isNull() const {
        return std::holds_alternative<std::monostate>(data);
    }

    bool isNumber() const {
        return std::holds_alternative<double>(data);
    }

    bool isString() const {
        return std::holds_alternative<std::string>(data);
    }

    bool isBool() const {
        return std::holds_alternative<bool>(data);
    }

    bool isList() const {
        return std::holds_alternative<std::shared_ptr<List>>(data);
    }

    double number(int line = 0) const {
        if (isNumber()) return std::get<double>(data);
        if (isBool()) return std::get<bool>(data) ? 1.0 : 0.0;

        throw MonteError(line, "ожидалось число");
    }

    std::string string() const {
        if (isString())
            return std::get<std::string>(data);

        if (isNumber()) {
            std::ostringstream out;
            out << std::get<double>(data);
            return out.str();
        }

        if (isBool())
            return std::get<bool>(data) ? "да" : "нет";

        if (isNull())
            return "пусто";

        if (isList()) {
            std::string result = "[";
            const auto& list =
                *std::get<std::shared_ptr<List>>(data);

            for (size_t i = 0; i < list.size(); ++i) {
                if (i) result += ", ";
                result += list[i].string();
            }

            return result + "]";
        }

        return "пусто";
    }

    bool truthy() const {
        if (isNull()) return false;
        if (isBool()) return std::get<bool>(data);
        if (isNumber()) return std::get<double>(data) != 0.0;
        if (isString()) return !std::get<std::string>(data).empty();

        if (isList())
            return !std::get<std::shared_ptr<List>>(data)->empty();

        return false;
    }
};

// ============================================================
// ЛЕКСЕР
// ============================================================

enum class MonteTokenType {
    End, Newline, Identifier, Number, String,
    LeftParen, RightParen, LeftBrace, RightBrace,
    LeftBracket, RightBracket,
    Comma, Dot, Semicolon,
    Plus, Minus, Star, Slash, Percent,
    Equal, EqualEqual, Bang, BangEqual,
    Less, LessEqual, Greater, GreaterEqual,
    And, Or
};

struct Token {
    MonteTokenType type;
    std::string text;
    int line;
};

class Lexer {
    const std::string& source;
    size_t pos = 0;
    int line = 1;

    char peek(int offset = 0) const {
        size_t p = pos + static_cast<size_t>(offset);
        return p < source.size() ? source[p] : '\0';
    }

    char advance() {
        if (pos >= source.size()) return '\0';
        return source[pos++];
    }

    bool match(char c) {
        if (peek() != c) return false;
        advance();
        return true;
    }

    static bool isIdentifierStart(unsigned char c) {
        return std::isalpha(c) || c == '_' || c >= 128;
    }

    static bool isIdentifierPart(unsigned char c) {
        return std::isalnum(c) || c == '_' || c >= 128;
    }

    void add(
        std::vector<Token>& out,
        MonteTokenType type,
        const std::string& text,
        int tokenLine
    ) {
        out.push_back({type, text, tokenLine});
    }

public:
    explicit Lexer(const std::string& text) : source(text) {}

    std::vector<Token> scan() {
        std::vector<Token> tokens;

        while (pos < source.size()) {
            char c = advance();

            if (c == ' ' || c == '\t' || c == '\r')
                continue;

            if (c == '\n') {
                add(tokens, MonteTokenType::Newline, "\\n", line++);
                continue;
            }

            if (c == '#') {
                while (peek() != '\n' && peek() != '\0')
                    advance();
                continue;
            }

            if (c == '/' && peek() == '/') {
                advance();

                while (peek() != '\n' && peek() != '\0')
                    advance();

                continue;
            }

            int tokenLine = line;

            if (c == '"') {
                std::string value;
                bool closed = false;

                while (peek() != '\0') {
                    char ch = advance();

                    if (ch == '"') {
                        closed = true;
                        break;
                    }

                    if (ch == '\n')
                        ++line;

                    if (ch == '\\') {
                        if (peek() == '\0')
                            break;

                        char escaped = advance();

                        switch (escaped) {
                            case 'n': value += '\n'; break;
                            case 't': value += '\t'; break;
                            case '"': value += '"'; break;
                            case '\\': value += '\\'; break;
                            default: value += escaped; break;
                        }
                    } else {
                        value += ch;
                    }
                }

                if (!closed)
                    throw MonteError(
                        tokenLine,
                        "строка не закрыта кавычкой"
                    );

                add(tokens, MonteTokenType::String, value, tokenLine);
                continue;
            }

            if (std::isdigit(static_cast<unsigned char>(c))) {
                std::string number(1, c);

                while (std::isdigit(
                           static_cast<unsigned char>(peek())) ||
                       peek() == '.') {

                    if (peek() == '.' &&
                        number.find('.') != std::string::npos)
                        break;

                    number += advance();
                }

                add(tokens, MonteTokenType::Number, number, tokenLine);
                continue;
            }

            if (isIdentifierStart(static_cast<unsigned char>(c))) {
                std::string word(1, c);

                while (isIdentifierPart(
                    static_cast<unsigned char>(peek()))) {
                    word += advance();
                }

                if (word == "и")
                    add(tokens, MonteTokenType::And, word, tokenLine);
                else if (word == "или")
                    add(tokens, MonteTokenType::Or, word, tokenLine);
                else if (word == "не")
                    add(tokens, MonteTokenType::Bang, word, tokenLine);
                else
                    add(tokens, MonteTokenType::Identifier, word, tokenLine);

                continue;
            }

            switch (c) {
                case '(': add(tokens, MonteTokenType::LeftParen, "(", tokenLine); break;
                case ')': add(tokens, MonteTokenType::RightParen, ")", tokenLine); break;
                case '{': add(tokens, MonteTokenType::LeftBrace, "{", tokenLine); break;
                case '}': add(tokens, MonteTokenType::RightBrace, "}", tokenLine); break;
                case '[': add(tokens, MonteTokenType::LeftBracket, "[", tokenLine); break;
                case ']': add(tokens, MonteTokenType::RightBracket, "]", tokenLine); break;
                case ',': add(tokens, MonteTokenType::Comma, ",", tokenLine); break;
                case '.': add(tokens, MonteTokenType::Dot, ".", tokenLine); break;
                case ';': add(tokens, MonteTokenType::Semicolon, ";", tokenLine); break;
                case '+': add(tokens, MonteTokenType::Plus, "+", tokenLine); break;
                case '-': add(tokens, MonteTokenType::Minus, "-", tokenLine); break;
                case '*': add(tokens, MonteTokenType::Star, "*", tokenLine); break;
                case '%': add(tokens, MonteTokenType::Percent, "%", tokenLine); break;
                case '/': add(tokens, MonteTokenType::Slash, "/", tokenLine); break;

                case '=':
                    if (match('='))
                        add(tokens, MonteTokenType::EqualEqual, "==", tokenLine);
                    else
                        add(tokens, MonteTokenType::Equal, "=", tokenLine);
                    break;

                case '!':
                    if (match('='))
                        add(tokens, MonteTokenType::BangEqual, "!=", tokenLine);
                    else
                        add(tokens, MonteTokenType::Bang, "!", tokenLine);
                    break;

                case '<':
                    if (match('='))
                        add(tokens, MonteTokenType::LessEqual, "<=", tokenLine);
                    else
                        add(tokens, MonteTokenType::Less, "<", tokenLine);
                    break;

                case '>':
                    if (match('='))
                        add(tokens, MonteTokenType::GreaterEqual, ">=", tokenLine);
                    else
                        add(tokens, MonteTokenType::Greater, ">", tokenLine);
                    break;

                case '&':
                    if (match('&'))
                        add(tokens, MonteTokenType::And, "&&", tokenLine);
                    else
                        throw MonteError(tokenLine, "неожиданный символ '&'");
                    break;

                case '|':
                    if (match('|'))
                        add(tokens, MonteTokenType::Or, "||", tokenLine);
                    else
                        throw MonteError(tokenLine, "неожиданный символ '|'");
                    break;

                default:
                    throw MonteError(
                        tokenLine,
                        "неизвестный символ: " + std::string(1, c)
                    );
            }
        }

        tokens.push_back({MonteTokenType::End, "", line});
        return tokens;
    }
};

// ============================================================
// AST
// ============================================================

struct Expr;
struct Stmt;

using ExprPtr = std::shared_ptr<Expr>;
using StmtPtr = std::shared_ptr<Stmt>;

struct Expr {
    enum class Kind {
        Literal, Variable, Unary, Binary,
        Call, List, Index, Assign
    };

    Kind kind;
    int line = 1;
    Value literal;
    std::string text;
    ExprPtr left;
    ExprPtr right;
    std::vector<ExprPtr> arguments;

    Expr(Kind k, int l) : kind(k), line(l) {}
};

struct Stmt {
    enum class Kind {
        Expression, Print, Variable, Block,
        If, While, Repeat, Function, Return,
        Break, Continue, Input, Module, Import
    };

    Kind kind;
    int line = 1;
    std::string name;
    ExprPtr expression;
    std::vector<std::string> parameters;
    std::vector<StmtPtr> body;
    std::vector<StmtPtr> alternative;

    Stmt(Kind k, int l) : kind(k), line(l) {}
};

// ============================================================
// ПАРСЕР
// ============================================================

class Parser {
    const std::vector<Token>& tokens;
    size_t current = 0;

    const Token& peek() const {
        return tokens[current];
    }

    const Token& previous() const {
        return tokens[current - 1];
    }

    bool check(MonteTokenType type) const {
        return peek().type == type;
    }

    bool atEnd() const {
        return check(MonteTokenType::End);
    }

    const Token& advance() {
        if (!atEnd())
            ++current;

        return previous();
    }

    bool match(MonteTokenType type) {
        if (!check(type))
            return false;

        advance();
        return true;
    }

    const Token& consume(
        MonteTokenType type,
        const std::string& message
    ) {
        if (check(type))
            return advance();

        throw MonteError(peek().line, message);
    }

    bool word(const std::string& value) const {
        return check(MonteTokenType::Identifier) &&
               peek().text == value;
    }

    bool matchWord(const std::string& value) {
        if (!word(value))
            return false;

        advance();
        return true;
    }

    void skipLines() {
        while (match(MonteTokenType::Newline) ||
               match(MonteTokenType::Semicolon)) {}
    }

    void endStatement() {
        if (!check(MonteTokenType::RightBrace) &&
            !atEnd() &&
            !check(MonteTokenType::Newline) &&
            !check(MonteTokenType::Semicolon)) {
            throw MonteError(
                peek().line,
                "ожидался конец команды или новая строка"
            );
        }

        skipLines();
    }

    StmtPtr statement() {
        skipLines();

        if (matchWord("добавить")) {
            auto s = std::make_shared<Stmt>(
                Stmt::Kind::Module, previous().line
            );

            s->name = consume(
                MonteTokenType::Identifier,
                "после «добавить» укажи название модуля"
            ).text;

            endStatement();
            return s;
        }

        if (matchWord("пиши")) {
            auto s = std::make_shared<Stmt>(
                Stmt::Kind::Print, previous().line
            );

            s->expression = expression();
            endStatement();
            return s;
        }

        if (matchWord("пусть")) {
            auto s = std::make_shared<Stmt>(
                Stmt::Kind::Variable, previous().line
            );

            s->name = consume(
                MonteTokenType::Identifier,
                "ожидалось имя переменной"
            ).text;

            consume(
                MonteTokenType::Equal,
                "ожидался знак '=' после имени переменной"
            );

            s->expression = expression();
            endStatement();
            return s;
        }

        if (matchWord("если")) {
            auto s = std::make_shared<Stmt>(
                Stmt::Kind::If, previous().line
            );

            s->expression = expression();
            s->body = block();
            skipLines();

            if (matchWord("иначе")) {
                if (word("если"))
                    s->alternative.push_back(statement());
                else
                    s->alternative = block();
            }

            return s;
        }

        if (matchWord("пока")) {
            auto s = std::make_shared<Stmt>(
                Stmt::Kind::While, previous().line
            );

            s->expression = expression();
            s->body = block();
            return s;
        }

        if (matchWord("повтори")) {
            auto s = std::make_shared<Stmt>(
                Stmt::Kind::Repeat, previous().line
            );

            s->expression = expression();
            s->body = block();
            return s;
        }

        if (matchWord("функция")) {
            auto s = std::make_shared<Stmt>(
                Stmt::Kind::Function, previous().line
            );

            s->name = consume(
                MonteTokenType::Identifier,
                "ожидалось имя функции"
            ).text;

            consume(
                MonteTokenType::LeftParen,
                "ожидалась '(' после имени функции"
            );

            if (!check(MonteTokenType::RightParen)) {
                do {
                    std::string parameter = consume(
                        MonteTokenType::Identifier,
                        "ожидалось имя параметра"
                    ).text;

                    if (std::find(
                        s->parameters.begin(),
                        s->parameters.end(),
                        parameter
                    ) != s->parameters.end()) {
                        throw MonteError(
                            previous().line,
                            "повторяющийся параметр: " + parameter
                        );
                    }

                    s->parameters.push_back(parameter);
                } while (match(MonteTokenType::Comma));
            }

            consume(
                MonteTokenType::RightParen,
                "ожидалась ')' после параметров"
            );

            s->body = block();
            return s;
        }

        if (matchWord("верни")) {
            auto s = std::make_shared<Stmt>(
                Stmt::Kind::Return, previous().line
            );

            if (!check(MonteTokenType::Newline) &&
                !check(MonteTokenType::RightBrace) &&
                !check(MonteTokenType::End) &&
                !check(MonteTokenType::Semicolon)) {
                s->expression = expression();
            }

            endStatement();
            return s;
        }

        if (matchWord("стоп")) {
            auto s = std::make_shared<Stmt>(
                Stmt::Kind::Break, previous().line
            );

            endStatement();
            return s;
        }

        if (matchWord("пропусти")) {
            auto s = std::make_shared<Stmt>(
                Stmt::Kind::Continue, previous().line
            );

            endStatement();
            return s;
        }

        if (matchWord("спроси")) {
            auto s = std::make_shared<Stmt>(
                Stmt::Kind::Input, previous().line
            );

            s->name = consume(
                MonteTokenType::Identifier,
                "после «спроси» укажи имя переменной"
            ).text;

            if (match(MonteTokenType::Comma))
                s->expression = expression();

            endStatement();
            return s;
        }

        if (matchWord("подключи")) {
            auto s = std::make_shared<Stmt>(
                Stmt::Kind::Import, previous().line
            );

            s->expression = expression();
            endStatement();
            return s;
        }

        if (match(MonteTokenType::LeftBrace)) {
            auto s = std::make_shared<Stmt>(
                Stmt::Kind::Block, previous().line
            );

            s->body = blockContents();
            return s;
        }

        auto s = std::make_shared<Stmt>(
            Stmt::Kind::Expression, peek().line
        );

        s->expression = expression();
        endStatement();
        return s;
    }

    std::vector<StmtPtr> blockContents() {
        std::vector<StmtPtr> result;
        skipLines();

        while (!check(MonteTokenType::RightBrace) && !atEnd()) {
            size_t before = current;
            result.push_back(statement());

            if (current == before)
                throw MonteError(
                    peek().line,
                    "ошибка разбора блока"
                );
        }

        consume(
            MonteTokenType::RightBrace,
            "ожидалась закрывающая скобка '}'"
        );

        return result;
    }

    std::vector<StmtPtr> block() {
        consume(
            MonteTokenType::LeftBrace,
            "ожидалась открывающая скобка '{'"
        );

        return blockContents();
    }

    ExprPtr expression() {
        return assignment();
    }

    ExprPtr assignment() {
        auto expr = logicalOr();

        if (match(MonteTokenType::Equal)) {
            Token op = previous();
            auto value = assignment();

            if (expr->kind != Expr::Kind::Variable)
                throw MonteError(
                    op.line,
                    "слева от '=' должно быть имя переменной"
                );

            auto result = std::make_shared<Expr>(
                Expr::Kind::Assign, op.line
            );

            result->text = expr->text;
            result->right = value;
            return result;
        }

        return expr;
    }

    ExprPtr logicalOr() {
        auto expr = logicalAnd();

        while (match(MonteTokenType::Or)) {
            Token op = previous();
            auto right = logicalAnd();

            auto e = std::make_shared<Expr>(
                Expr::Kind::Binary, op.line
            );

            e->text = op.text;
            e->left = expr;
            e->right = right;
            expr = e;
        }

        return expr;
    }

    ExprPtr logicalAnd() {
        auto expr = equality();

        while (match(MonteTokenType::And)) {
            Token op = previous();
            auto right = equality();

            auto e = std::make_shared<Expr>(
                Expr::Kind::Binary, op.line
            );

            e->text = op.text;
            e->left = expr;
            e->right = right;
            expr = e;
        }

        return expr;
    }

    ExprPtr equality() {
        auto expr = comparison();

        while (match(MonteTokenType::EqualEqual) ||
               match(MonteTokenType::BangEqual)) {
            Token op = previous();
            auto right = comparison();

            auto e = std::make_shared<Expr>(
                Expr::Kind::Binary, op.line
            );

            e->text = op.text;
            e->left = expr;
            e->right = right;
            expr = e;
        }

        return expr;
    }

    ExprPtr comparison() {
        auto expr = term();

        while (match(MonteTokenType::Less) ||
               match(MonteTokenType::LessEqual) ||
               match(MonteTokenType::Greater) ||
               match(MonteTokenType::GreaterEqual)) {
            Token op = previous();
            auto right = term();

            auto e = std::make_shared<Expr>(
                Expr::Kind::Binary, op.line
            );

            e->text = op.text;
            e->left = expr;
            e->right = right;
            expr = e;
        }

        return expr;
    }

    ExprPtr term() {
        auto expr = factor();

        while (match(MonteTokenType::Plus) ||
               match(MonteTokenType::Minus)) {
            Token op = previous();
            auto right = factor();

            auto e = std::make_shared<Expr>(
                Expr::Kind::Binary, op.line
            );

            e->text = op.text;
            e->left = expr;
            e->right = right;
            expr = e;
        }

        return expr;
    }

    ExprPtr factor() {
        auto expr = unary();

        while (match(MonteTokenType::Star) ||
               match(MonteTokenType::Slash) ||
               match(MonteTokenType::Percent)) {
            Token op = previous();
            auto right = unary();

            auto e = std::make_shared<Expr>(
                Expr::Kind::Binary, op.line
            );

            e->text = op.text;
            e->left = expr;
            e->right = right;
            expr = e;
        }

        return expr;
    }

    ExprPtr unary() {
        if (match(MonteTokenType::Bang) ||
            match(MonteTokenType::Minus)) {
            Token op = previous();
            auto right = unary();

            auto e = std::make_shared<Expr>(
                Expr::Kind::Unary, op.line
            );

            e->text = op.text;
            e->right = right;
            return e;
        }

        return call();
    }

    ExprPtr call() {
        auto expr = primary();

        while (true) {
            if (match(MonteTokenType::LeftParen)) {
                auto e = std::make_shared<Expr>(
                    Expr::Kind::Call, previous().line
                );

                e->left = expr;

                if (!check(MonteTokenType::RightParen)) {
                    do {
                        e->arguments.push_back(expression());
                    } while (match(MonteTokenType::Comma));
                }

                consume(
                    MonteTokenType::RightParen,
                    "ожидалась ')' после аргументов"
                );

                expr = e;
            } else if (match(MonteTokenType::LeftBracket)) {
                auto e = std::make_shared<Expr>(
                    Expr::Kind::Index, previous().line
                );

                e->left = expr;
                e->right = expression();

                consume(
                    MonteTokenType::RightBracket,
                    "ожидалась ']' после индекса"
                );

                expr = e;
            } else {
                break;
            }
        }

        return expr;
    }

    ExprPtr primary() {
        if (match(MonteTokenType::Number)) {
            auto e = std::make_shared<Expr>(
                Expr::Kind::Literal, previous().line
            );

            try {
                e->literal = std::stod(previous().text);
            } catch (...) {
                throw MonteError(
                    previous().line,
                    "некорректное число"
                );
            }

            return e;
        }

        if (match(MonteTokenType::String)) {
            auto e = std::make_shared<Expr>(
                Expr::Kind::Literal, previous().line
            );

            e->literal = previous().text;
            return e;
        }

        if (matchWord("да") || matchWord("true")) {
            auto e = std::make_shared<Expr>(
                Expr::Kind::Literal, previous().line
            );

            e->literal = true;
            return e;
        }

        if (matchWord("нет") || matchWord("false")) {
            auto e = std::make_shared<Expr>(
                Expr::Kind::Literal, previous().line
            );

            e->literal = false;
            return e;
        }

        if (matchWord("пусто") || matchWord("null")) {
            return std::make_shared<Expr>(
                Expr::Kind::Literal, previous().line
            );
        }

        if (match(MonteTokenType::Identifier)) {
            auto e = std::make_shared<Expr>(
                Expr::Kind::Variable, previous().line
            );

            e->text = previous().text;
            return e;
        }

        if (match(MonteTokenType::LeftParen)) {
            auto e = expression();

            consume(
                MonteTokenType::RightParen,
                "ожидалась ')'"
            );

            return e;
        }

        if (match(MonteTokenType::LeftBracket)) {
            auto e = std::make_shared<Expr>(
                Expr::Kind::List, previous().line
            );

            if (!check(MonteTokenType::RightBracket)) {
                do {
                    e->arguments.push_back(expression());
                } while (match(MonteTokenType::Comma));
            }

            consume(
                MonteTokenType::RightBracket,
                "ожидалась ']' после списка"
            );

            return e;
        }

        throw MonteError(
            peek().line,
            "ожидалось выражение, получено: " + peek().text
        );
    }

public:
    explicit Parser(const std::vector<Token>& t) : tokens(t) {}

    std::vector<StmtPtr> parse() {
        std::vector<StmtPtr> result;
        skipLines();

        while (!atEnd()) {
            size_t before = current;
            result.push_back(statement());

            if (before == current)
                throw MonteError(
                    peek().line,
                    "парсер не может продолжить"
                );
        }

        return result;
    }
};

// ============================================================
// ОКРУЖЕНИЕ И ФУНКЦИИ
// ============================================================

struct Environment {
    std::map<std::string, Value> values;
    std::shared_ptr<Environment> parent;

    explicit Environment(std::shared_ptr<Environment> p = nullptr)
        : parent(std::move(p)) {}

    void define(const std::string& name, const Value& value) {
        values[name] = value;
    }

    bool exists(const std::string& name) const {
        if (values.count(name))
            return true;

        return parent && parent->exists(name);
    }

    Value get(const std::string& name, int line) const {
        auto it = values.find(name);

        if (it != values.end())
            return it->second;

        if (parent)
            return parent->get(name, line);

        throw MonteError(
            line,
            "неизвестная переменная: " + name
        );
    }

    void set(
        const std::string& name,
        const Value& value,
        int line
    ) {
        auto it = values.find(name);

        if (it != values.end()) {
            it->second = value;
            return;
        }

        if (parent && parent->exists(name)) {
            parent->set(name, value, line);
            return;
        }

        throw MonteError(
            line,
            "переменная не объявлена: " + name
        );
    }
};

struct Function {
    std::vector<std::string> parameters;
    std::vector<StmtPtr> body;
    std::shared_ptr<Environment> closure;
};

struct ReturnSignal {
    Value value;
    explicit ReturnSignal(Value v) : value(std::move(v)) {}
};

struct BreakSignal {};
struct ContinueSignal {};

// ============================================================
// ИНТЕРПРЕТАТОР
// ============================================================

class Interpreter {
    std::shared_ptr<Environment> globals =
        std::make_shared<Environment>();

    std::shared_ptr<Environment> environment = globals;

    std::map<std::string, Function> functions;
    std::map<std::string, bool> modules;

    fs::path projectRoot;

    std::set<fs::path> activeImports;

    int callDepth = 0;
    int loopDepth = 0;
    int executedStatements = 0;

    static constexpr int MAX_CALL_DEPTH = 128;
    static constexpr int MAX_LOOP_ITERATIONS = 100000;
    static constexpr int MAX_STATEMENTS = 1000000;
    static constexpr size_t MAX_FILE_SIZE = 16 * 1024 * 1024;

    // --------------------------------------------------------
    // ПРОВЕРКА ПУТЕЙ
    // --------------------------------------------------------

    static bool isInside(
        const fs::path& root,
        const fs::path& target
    ) {
        auto r = root.begin();
        auto t = target.begin();

        for (; r != root.end(); ++r, ++t) {
            if (t == target.end() || *r != *t)
                return false;
        }

        return true;
    }

    fs::path canonicalRoot(int line) const {
        try {
            return fs::canonical(projectRoot);
        } catch (const fs::filesystem_error& e) {
            throw MonteError(
                line,
                "не удалось проверить папку проекта: " +
                std::string(e.what())
            );
        }
    }

    fs::path safePath(
        const std::string& filename,
        int line
    ) {
        fs::path candidate = fs::u8path(filename);

        if (candidate.empty())
            throw MonteError(line, "пустой путь");

        if (candidate.is_absolute() || candidate.has_root_name())
            throw MonteError(
                line,
                "абсолютные пути запрещены: используй путь внутри проекта"
            );

        for (const auto& part : candidate) {
            if (part == "..")
                throw MonteError(
                    line,
                    "выход за пределы папки проекта запрещён"
                );
        }

        fs::path root = canonicalRoot(line);
        fs::path result = (root / candidate).lexically_normal();

        if (!isInside(root, result))
            throw MonteError(
                line,
                "путь выходит за пределы проекта"
            );

        // Проверяем существующие части пути на символические ссылки.
        fs::path current = root;

        for (const auto& part : candidate) {
            current /= part;

            if (!fs::exists(current))
                continue;

            fs::path canonicalPart;

            try {
                canonicalPart = fs::canonical(current);
            } catch (const fs::filesystem_error& e) {
                throw MonteError(
                    line,
                    "не удалось проверить компонент пути: " +
                    std::string(e.what())
                );
            }

            if (!isInside(root, canonicalPart))
                throw MonteError(
                    line,
                    "символическая ссылка выходит за пределы проекта"
                );
        }

        return result;
    }

    fs::path safeExistingPath(
        const std::string& filename,
        int line
    ) {
        fs::path path = safePath(filename, line);

        if (!fs::exists(path))
            throw MonteError(
                line,
                "файл не найден: " + filename
            );

        try {
            fs::path root = canonicalRoot(line);
            fs::path canonicalFile = fs::canonical(path);

            if (!isInside(root, canonicalFile))
                throw MonteError(
                    line,
                    "ресурс находится за пределами папки проекта"
                );

            return canonicalFile;
        } catch (const fs::filesystem_error& e) {
            throw MonteError(
                line,
                "не удалось проверить путь ресурса: " +
                std::string(e.what())
            );
        }
    }

    bool isImageExtension(const fs::path& path) {
        std::string ext = path.extension().string();

        for (char& c : ext) {
            c = static_cast<char>(
                std::tolower(static_cast<unsigned char>(c))
            );
        }

        return ext == ".png" ||
               ext == ".jpg" ||
               ext == ".jpeg" ||
               ext == ".bmp" ||
               ext == ".gif" ||
               ext == ".webp";
    }

    fs::path resolveImage(
        const std::string& filename,
        int line
    ) {
        fs::path requested = fs::u8path(filename);

        if (!isImageExtension(requested))
            throw MonteError(
                line,
                "неподдерживаемый формат изображения: " +
                requested.extension().string()
            );

        fs::path path = safeExistingPath(filename, line);

        if (!fs::is_regular_file(path))
            throw MonteError(
                line,
                "указанный ресурс не является файлом"
            );

        return path;
    }

    void requireModule(
        const std::string& name,
        int line
    ) {
        if (!modules[name])
            throw MonteError(
                line,
                "модуль «" + name +
                "» не подключён. Добавь «добавить " +
                name + "» в начале файла"
            );
    }

    bool equalValues(const Value& a, const Value& b) {
        if (a.isNumber() && b.isNumber())
            return a.number() == b.number();

        if (a.isString() && b.isString())
            return a.string() == b.string();

        if (a.isBool() && b.isBool())
            return a.truthy() == b.truthy();

        if (a.isNull() && b.isNull())
            return true;

        return false;
    }

    // --------------------------------------------------------
    // ВЫЧИСЛЕНИЕ ВЫРАЖЕНИЙ
    // --------------------------------------------------------

    Value evaluate(const ExprPtr& e) {
        if (!e)
            return Value();

        switch (e->kind) {
            case Expr::Kind::Literal:
                return e->literal;

            case Expr::Kind::Variable:
                return environment->get(e->text, e->line);

            case Expr::Kind::Assign: {
                Value value = evaluate(e->right);
                environment->set(e->text, value, e->line);
                return value;
            }

            case Expr::Kind::List: {
                Value::List list;

                for (const auto& item : e->arguments)
                    list.push_back(evaluate(item));

                return Value(std::move(list));
            }

            case Expr::Kind::Index: {
                Value target = evaluate(e->left);
                Value index = evaluate(e->right);

                double rawIndex = index.number(e->line);

                if (!std::isfinite(rawIndex) ||
                    rawIndex < 0 ||
                    rawIndex > static_cast<double>(
                        std::numeric_limits<int>::max()
                    )) {
                    throw MonteError(
                        e->line,
                        "некорректный индекс"
                    );
                }

                int i = static_cast<int>(rawIndex);

                if (target.isList()) {
                    auto& list =
                        *std::get<std::shared_ptr<Value::List>>(
                            target.data
                        );

                    if (static_cast<size_t>(i) >= list.size())
                        throw MonteError(
                            e->line,
                            "индекс списка вне диапазона"
                        );

                    return list[static_cast<size_t>(i)];
                }

                if (target.isString()) {
                    const auto& str = target.string();

                    if (static_cast<size_t>(i) >= str.size())
                        throw MonteError(
                            e->line,
                            "индекс строки вне диапазона"
                        );

                    return std::string(
                        1,
                        str[static_cast<size_t>(i)]
                    );
                }

                throw MonteError(
                    e->line,
                    "индексировать можно только список или строку"
                );
            }

            case Expr::Kind::Unary: {
                Value value = evaluate(e->right);

                if (e->text == "-")
                    return Value(-value.number(e->line));

                if (e->text == "не" || e->text == "!")
                    return Value(!value.truthy());

                throw MonteError(
                    e->line,
                    "неизвестная унарная операция"
                );
            }

            case Expr::Kind::Binary: {
                Value left = evaluate(e->left);

                if (e->text == "и" || e->text == "&&") {
                    if (!left.truthy())
                        return Value(false);

                    return Value(evaluate(e->right).truthy());
                }

                if (e->text == "или" || e->text == "||") {
                    if (left.truthy())
                        return Value(true);

                    return Value(evaluate(e->right).truthy());
                }

                Value right = evaluate(e->right);

                if (e->text == "+") {
                    if (left.isString() || right.isString())
                        return Value(
                            left.string() + right.string()
                        );

                    if (left.isList() && right.isList()) {
                        Value::List combined =
                            *std::get<std::shared_ptr<Value::List>>(
                                left.data
                            );

                        const auto& second =
                            *std::get<std::shared_ptr<Value::List>>(
                                right.data
                            );

                        combined.insert(
                            combined.end(),
                            second.begin(),
                            second.end()
                        );

                        return Value(std::move(combined));
                    }

                    return Value(
                        left.number(e->line) +
                        right.number(e->line)
                    );
                }

                if (e->text == "-")
                    return Value(
                        left.number(e->line) -
                        right.number(e->line)
                    );

                if (e->text == "*")
                    return Value(
                        left.number(e->line) *
                        right.number(e->line)
                    );

                if (e->text == "/") {
                    double divisor = right.number(e->line);

                    if (divisor == 0)
                        throw MonteError(
                            e->line,
                            "деление на ноль"
                        );

                    return Value(
                        left.number(e->line) / divisor
                    );
                }

                if (e->text == "%") {
                    double divisor = right.number(e->line);

                    if (divisor == 0)
                        throw MonteError(
                            e->line,
                            "остаток от деления на ноль"
                        );

                    return Value(
                        std::fmod(
                            left.number(e->line),
                            divisor
                        )
                    );
                }

                if (e->text == "==")
                    return Value(equalValues(left, right));

                if (e->text == "!=")
                    return Value(!equalValues(left, right));

                if (e->text == "<" || e->text == ">" ||
                    e->text == "<=" || e->text == ">=") {

                    if (left.isString() && right.isString()) {
                        const auto a = left.string();
                        const auto b = right.string();

                        if (e->text == "<") return Value(a < b);
                        if (e->text == ">") return Value(a > b);
                        if (e->text == "<=") return Value(a <= b);
                        if (e->text == ">=") return Value(a >= b);
                    }

                    double a = left.number(e->line);
                    double b = right.number(e->line);

                    if (e->text == "<") return Value(a < b);
                    if (e->text == ">") return Value(a > b);
                    if (e->text == "<=") return Value(a <= b);
                    if (e->text == ">=") return Value(a >= b);
                }

                throw MonteError(
                    e->line,
                    "неизвестная операция: " + e->text
                );
            }

            case Expr::Kind::Call: {
                if (!e->left ||
                    e->left->kind != Expr::Kind::Variable) {
                    throw MonteError(
                        e->line,
                        "вызывать можно только функцию по имени"
                    );
                }

                std::string name = e->left->text;
                std::vector<Value> args;

                for (const auto& arg : e->arguments)
                    args.push_back(evaluate(arg));

                return callFunction(name, args, e->line);
            }

            default:
                throw MonteError(
                    e->line,
                    "неподдерживаемое выражение"
                );
        }
    }

    // --------------------------------------------------------
    // ВЫЗОВ ФУНКЦИЙ
    // --------------------------------------------------------

    Value callFunction(
        const std::string& name,
        const std::vector<Value>& args,
        int line
    ) {
        if (name == "длина") {
            if (args.size() != 1)
                throw MonteError(
                    line,
                    "длина() принимает один аргумент"
                );

            if (args[0].isString())
                return Value(static_cast<double>(
                    args[0].string().size()
                ));

            if (args[0].isList()) {
                auto list =
                    std::get<std::shared_ptr<Value::List>>(
                        args[0].data
                    );

                return Value(static_cast<double>(list->size()));
            }

            throw MonteError(
                line,
                "длина() принимает строку или список"
            );
        }

        if (name == "число") {
            if (args.size() != 1)
                throw MonteError(
                    line,
                    "число() принимает один аргумент"
                );

            if (args[0].isNumber())
                return args[0];

            try {
                size_t used = 0;
                std::string text = args[0].string();
                double result = std::stod(text, &used);

                if (used != text.size() || !std::isfinite(result))
                    throw std::runtime_error("invalid number");

                return Value(result);
            } catch (...) {
                throw MonteError(
                    line,
                    "невозможно преобразовать в число"
                );
            }
        }

        if (name == "строка") {
            if (args.size() != 1)
                throw MonteError(
                    line,
                    "строка() принимает один аргумент"
                );

            return Value(args[0].string());
        }

        if (name == "тип") {
            if (args.size() != 1)
                throw MonteError(
                    line,
                    "тип() принимает один аргумент"
                );

            if (args[0].isNull()) return Value("пусто");
            if (args[0].isNumber()) return Value("число");
            if (args[0].isString()) return Value("строка");
            if (args[0].isBool()) return Value("логический");
            if (args[0].isList()) return Value("список");
        }

        if (name == "округли") {
            if (args.size() != 1)
                throw MonteError(
                    line,
                    "округли() принимает один аргумент"
                );

            return Value(std::round(args[0].number(line)));
        }

        if (name == "корень") {
            if (args.size() != 1)
                throw MonteError(
                    line,
                    "корень() принимает один аргумент"
                );

            double n = args[0].number(line);

            if (n < 0)
                throw MonteError(
                    line,
                    "нельзя извлечь корень отрицательного числа"
                );

            return Value(std::sqrt(n));
        }

        if (name == "абсолют") {
            if (args.size() != 1)
                throw MonteError(
                    line,
                    "абсолют() принимает один аргумент"
                );

            return Value(std::abs(args[0].number(line)));
        }

        if (name == "минимум" || name == "максимум") {
            if (args.size() != 2)
                throw MonteError(
                    line,
                    name + "() принимает два аргумента"
                );

            double a = args[0].number(line);
            double b = args[1].number(line);

            return Value(
                name == "минимум"
                    ? std::min(a, b)
                    : std::max(a, b)
            );
        }

        // ФАЙЛЫ

        if (name == "файл_читать") {
            requireModule("Файлы", line);

            if (args.size() != 1)
                throw MonteError(
                    line,
                    "файл_читать() принимает имя файла"
                );

            fs::path path = safeExistingPath(
                args[0].string(), line
            );

            if (!fs::is_regular_file(path))
                throw MonteError(
                    line,
                    "указанный путь не является файлом"
                );

            auto size = fs::file_size(path);

            if (size > MAX_FILE_SIZE)
                throw MonteError(
                    line,
                    "файл слишком большой (лимит 16 МБ)"
                );

            std::ifstream file(path, std::ios::binary);

            if (!file)
                throw MonteError(
                    line,
                    "не удалось открыть файл: " + path.string()
                );

            std::ostringstream content;
            content << file.rdbuf();

            return Value(content.str());
        }

        if (name == "файл_записать") {
            requireModule("Файлы", line);

            if (args.size() != 2)
                throw MonteError(
                    line,
                    "файл_записать() принимает путь и текст"
                );

            fs::path path = safePath(
                args[0].string(), line
            );

            if (!path.parent_path().empty())
                fs::create_directories(path.parent_path());

            // Повторная проверка после создания каталогов.
            path = safePath(args[0].string(), line);

            std::ofstream file(path, std::ios::binary);

            if (!file)
                throw MonteError(
                    line,
                    "не удалось создать файл"
                );

            std::string content = args[1].string();

            if (content.size() > MAX_FILE_SIZE)
                throw MonteError(
                    line,
                    "слишком большой объём записи (лимит 16 МБ)"
                );

            file.write(
                content.data(),
                static_cast<std::streamsize>(content.size())
            );

            if (!file)
                throw MonteError(
                    line,
                    "ошибка при записи файла"
                );

            return Value(true);
        }

        if (name == "файл_существует") {
            requireModule("Файлы", line);

            if (args.size() != 1)
                throw MonteError(
                    line,
                    "файл_существует() принимает один путь"
                );

            return Value(fs::exists(
                safePath(args[0].string(), line)
            ));
        }

        // ИЗОБРАЖЕНИЯ

        if (name == "изображение" ||
            name == "изображение_путь") {

            requireModule("Изображения", line);

            if (args.size() != 1)
                throw MonteError(
                    line,
                    name + "() принимает один путь"
                );

            fs::path path = resolveImage(
                args[0].string(), line
            );

            return Value(path.u8string());
        }

        if (name == "изображение_есть") {
            requireModule("Изображения", line);

            if (args.size() != 1)
                throw MonteError(
                    line,
                    "изображение_есть() принимает один путь"
                );

            fs::path requested = fs::u8path(
                args[0].string()
            );

            if (!isImageExtension(requested))
                return Value(false);

            fs::path path = safePath(
                args[0].string(), line
            );

            if (!fs::exists(path))
                return Value(false);

            path = safeExistingPath(
                args[0].string(), line
            );

            return Value(fs::is_regular_file(path));
        }

        if (name == "показать_картинку") {
            requireModule("Изображения", line);

            if (args.size() != 1)
                throw MonteError(
                    line,
                    "показать_картинку() принимает один путь"
                );

            fs::path path = resolveImage(
                args[0].string(), line
            );

#ifdef _WIN32
            HINSTANCE result = ShellExecuteW(
                nullptr,
                L"open",
                path.c_str(),
                nullptr,
                nullptr,
                SW_SHOWNORMAL
            );

            if (reinterpret_cast<std::intptr_t>(result) <= 32) {
                throw MonteError(
                    line,
                    "Windows не смогла открыть изображение"
                );
            }

            return Value(true);
#else
            throw MonteError(
                line,
                "показать_картинку() поддерживается только в Windows"
            );
#endif
        }

        // ПОЛЬЗОВАТЕЛЬСКИЕ ФУНКЦИИ

        auto it = functions.find(name);

        if (it == functions.end())
            throw MonteError(
                line,
                "неизвестная функция: " + name
            );

        if (args.size() != it->second.parameters.size()) {
            throw MonteError(
                line,
                "функция «" + name + "» ожидает " +
                std::to_string(it->second.parameters.size()) +
                " аргументов, получено " +
                std::to_string(args.size())
            );
        }

        if (callDepth >= MAX_CALL_DEPTH)
            throw MonteError(
                line,
                "превышена глубина вызовов функций"
            );

        auto local =
            std::make_shared<Environment>(it->second.closure);

        for (size_t i = 0; i < args.size(); ++i)
            local->define(it->second.parameters[i], args[i]);

        auto previousEnvironment = environment;
        environment = local;
        ++callDepth;

        Value result;

        try {
            executeBlock(it->second.body);
        } catch (const ReturnSignal& signal) {
            result = signal.value;
        } catch (...) {
            environment = previousEnvironment;
            --callDepth;
            throw;
        }

        environment = previousEnvironment;
        --callDepth;

        return result;
    }

    // --------------------------------------------------------
    // ВЫПОЛНЕНИЕ КОМАНД
    // --------------------------------------------------------

    void executeBlock(const std::vector<StmtPtr>& statements) {
        for (const auto& statement : statements) {
            if (++executedStatements > MAX_STATEMENTS)
                throw MonteError(
                    statement->line,
                    "превышен лимит выполненных команд"
                );

            execute(statement);
        }
    }

    void execute(const StmtPtr& s) {
        switch (s->kind) {
            case Stmt::Kind::Expression:
                evaluate(s->expression);
                return;

            case Stmt::Kind::Print:
                std::cout
                    << evaluate(s->expression).string()
                    << '\n';
                return;

            case Stmt::Kind::Variable:
                environment->define(
                    s->name,
                    evaluate(s->expression)
                );
                return;

            case Stmt::Kind::Block: {
                auto old = environment;
                environment =
                    std::make_shared<Environment>(old);

                try {
                    executeBlock(s->body);
                } catch (...) {
                    environment = old;
                    throw;
                }

                environment = old;
                return;
            }

            case Stmt::Kind::If: {
                if (evaluate(s->expression).truthy())
                    executeBlock(s->body);
                else
                    executeBlock(s->alternative);

                return;
            }

            case Stmt::Kind::While: {
                int iterations = 0;
                ++loopDepth;

                try {
                    while (evaluate(s->expression).truthy()) {
                        if (++iterations > MAX_LOOP_ITERATIONS)
                            throw MonteError(
                                s->line,
                                "превышен лимит итераций цикла"
                            );

                        try {
                            executeBlock(s->body);
                        } catch (const ContinueSignal&) {
                            continue;
                        } catch (const BreakSignal&) {
                            break;
                        }
                    }
                } catch (...) {
                    --loopDepth;
                    throw;
                }

                --loopDepth;
                return;
            }

            case Stmt::Kind::Repeat: {
                double count =
                    evaluate(s->expression).number(s->line);

                if (!std::isfinite(count) ||
                    count < 0 ||
                    count > MAX_LOOP_ITERATIONS) {
                    throw MonteError(
                        s->line,
                        "повтори: количество должно быть от 0 до 100000"
                    );
                }

                ++loopDepth;

                try {
                    for (int i = 0;
                         i < static_cast<int>(count);
                         ++i) {
                        try {
                            executeBlock(s->body);
                        } catch (const ContinueSignal&) {
                            continue;
                        } catch (const BreakSignal&) {
                            break;
                        }
                    }
                } catch (...) {
                    --loopDepth;
                    throw;
                }

                --loopDepth;
                return;
            }

            case Stmt::Kind::Function: {
                Function function;
                function.parameters = s->parameters;
                function.body = s->body;
                function.closure = environment;

                functions[s->name] = std::move(function);
                return;
            }

            case Stmt::Kind::Return:
                throw ReturnSignal(
                    s->expression
                        ? evaluate(s->expression)
                        : Value()
                );

            case Stmt::Kind::Break:
                if (loopDepth <= 0)
                    throw MonteError(
                        s->line,
                        "«стоп» можно использовать только внутри цикла"
                    );

                throw BreakSignal();

            case Stmt::Kind::Continue:
                if (loopDepth <= 0)
                    throw MonteError(
                        s->line,
                        "«пропусти» можно использовать только внутри цикла"
                    );

                throw ContinueSignal();

            case Stmt::Kind::Input: {
                if (s->expression)
                    std::cout
                        << evaluate(s->expression).string();

                std::string input;

                if (!std::getline(std::cin, input))
                    throw MonteError(
                        s->line,
                        "не удалось прочитать ввод"
                    );

                environment->define(
                    s->name,
                    Value(input)
                );

                return;
            }

            case Stmt::Kind::Module: {
                static const std::vector<std::string> known = {
                    "Файлы",
                    "Окна",
                    "Windows",
                    "3D",
                    "Звук",
                    "Интернет",
                    "Математика",
                    "Изображения"
                };

                bool found = false;

                for (const auto& module : known) {
                    if (module == s->name) {
                        found = true;
                        break;
                    }
                }

                if (!found)
                    throw MonteError(
                        s->line,
                        "неизвестный модуль: " + s->name
                    );

                modules[s->name] = true;
                return;
            }

            case Stmt::Kind::Import: {
                requireModule("Файлы", s->line);

                Value filename = evaluate(s->expression);

                fs::path path = safeExistingPath(
                    filename.string(), s->line
                );

                if (path.extension() != ".mtx")
                    throw MonteError(
                        s->line,
                        "импортировать можно только файлы .mtx"
                    );

                if (!fs::is_regular_file(path))
                    throw MonteError(
                        s->line,
                        "импортируемый путь не является файлом"
                    );

                // Защита от циклического импорта.
                if (activeImports.count(path))
                    throw MonteError(
                        s->line,
                        "обнаружен циклический импорт: " +
                        path.string()
                    );

                auto size = fs::file_size(path);

                if (size > MAX_FILE_SIZE)
                    throw MonteError(
                        s->line,
                        "файл импорта слишком большой"
                    );

                std::ifstream file(path, std::ios::binary);

                if (!file)
                    throw MonteError(
                        s->line,
                        "не удалось открыть файл для импорта"
                    );

                std::ostringstream content;
                content << file.rdbuf();

                activeImports.insert(path);

                try {
                    runSource(
                        content.str(),
                        path.string()
                    );
                } catch (...) {
                    activeImports.erase(path);
                    throw;
                }

                activeImports.erase(path);
                return;
            }
        }
    }

    void runSource(
        const std::string& source,
        const std::string& filename
    ) {
        try {
            Lexer lexer(source);
            auto tokens = lexer.scan();

            Parser parser(tokens);
            auto statements = parser.parse();

            executeBlock(statements);
        } catch (const MonteError&) {
            throw;
        } catch (const ReturnSignal&) {
            throw MonteError(
                1,
                "«верни» нельзя использовать вне функции"
            );
        } catch (const BreakSignal&) {
            throw MonteError(
                1,
                "«стоп» нельзя использовать вне цикла"
            );
        } catch (const ContinueSignal&) {
            throw MonteError(
                1,
                "«пропусти» нельзя использовать вне цикла"
            );
        } catch (const std::exception& e) {
            throw MonteError(
                1,
                "внутренняя ошибка при выполнении " +
                filename + ": " + e.what()
            );
        }
    }

public:
    explicit Interpreter(const fs::path& root) {
        projectRoot = fs::absolute(root).lexically_normal();
    }

    void runFile(const fs::path& filename) {
        fs::path fullPath =
            fs::absolute(filename).lexically_normal();

        if (!fs::exists(fullPath))
            throw MonteError(
                1,
                "файл не найден: " + fullPath.string()
            );

        if (!fs::is_regular_file(fullPath))
            throw MonteError(
                1,
                "указанный путь не является файлом"
            );

        fullPath = fs::canonical(fullPath);
        projectRoot = fullPath.parent_path();

        auto size = fs::file_size(fullPath);

        if (size > MAX_FILE_SIZE)
            throw MonteError(
                1,
                "файл программы слишком большой (лимит 16 МБ)"
            );

        std::ifstream file(fullPath, std::ios::binary);

        if (!file)
            throw MonteError(
                1,
                "не удалось прочитать файл: " +
                fullPath.string()
            );

        std::ostringstream source;
        source << file.rdbuf();

        activeImports.insert(fullPath);

        try {
            runSource(
                source.str(),
                fullPath.string()
            );
        } catch (...) {
            activeImports.erase(fullPath);
            throw;
        }

        activeImports.erase(fullPath);
    }
};

// ============================================================
// ТОЧКА ВХОДА
// ============================================================

#ifdef _WIN32

int wmain(int argc, wchar_t* argv[]) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    std::cout << "MONTE v0.5\n";
    std::cout << "Язык программирования MONTE\n\n";

    if (argc < 2) {
        std::cout << "Использование:\n";
        std::cout << "  monte.exe программа.mtx\n";
        std::cout << "  monte.exe запуск программа.mtx\n";
        return 0;
    }

    int fileArgument = 1;

    if (std::wstring(argv[1]) == L"запуск")
        fileArgument = 2;

    if (argc <= fileArgument) {
        std::cerr << "Ошибка: не указан файл .mtx\n";
        return 1;
    }

    try {
        fs::path file(argv[fileArgument]);

        Interpreter interpreter(file.parent_path());
        interpreter.runFile(file);

        return 0;
    } catch (const MonteError& e) {
        std::cerr << errorText(e) << '\n';
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "MONTE: " << e.what() << '\n';
        return 1;
    }
}

#else

int main(int argc, char* argv[]) {
    std::cout << "MONTE v0.5\n";
    std::cout << "Язык программирования MONTE\n\n";

    if (argc < 2) {
        std::cout << "Использование:\n";
        std::cout << "  monte программа.mtx\n";
        return 0;
    }

    try {
        fs::path file = fs::u8path(argv[1]);

        Interpreter interpreter(file.parent_path());
        interpreter.runFile(file);

        return 0;
    } catch (const MonteError& e) {
        std::cerr << errorText(e) << '\n';
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "MONTE: " << e.what() << '\n';
        return 1;
    }
}

#endif
