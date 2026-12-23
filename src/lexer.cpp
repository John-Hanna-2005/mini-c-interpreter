#include "lexer.h"

#include <unordered_map>

#include "error.h"

namespace {

const std::unordered_map<std::string, Tok> keywords = {
    {"program", Tok::Program}, {"int", Tok::Int},       {"float", Tok::Float},
    {"bool", Tok::Bool},       {"char", Tok::Char},     {"string", Tok::String},
    {"if", Tok::If},           {"else", Tok::Else},     {"print", Tok::Print},
    {"true", Tok::BoolLit},    {"false", Tok::BoolLit},
};

// <cctype> depends on the locale and is undefined for negative chars.
bool isDigit(char c) { return c >= '0' && c <= '9'; }
bool isLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool isNameChar(char c) { return isLetter(c) || isDigit(c) || c == '_'; }

class Lexer {
public:
    explicit Lexer(const std::string& source) : source(source) {}

    std::vector<Token> run() {
        std::vector<Token> tokens;
        do {
            skipBlanksAndComments();
            tokens.push_back(next());
        } while (tokens.back().kind != Tok::End);
        return tokens;
    }

private:
    const std::string& source;
    std::size_t pos = 0;
    int line = 1;

    bool atEnd() const { return pos >= source.size(); }
    char peek(std::size_t ahead = 0) const {
        return pos + ahead < source.size() ? source[pos + ahead] : '\0';
    }
    char advance() {
        char c = source[pos++];
        if (c == '\n') ++line;
        return c;
    }
    bool match(char expected) {
        if (atEnd() || peek() != expected) return false;
        ++pos;
        return true;
    }

    void skipBlanksAndComments() {
        while (!atEnd()) {
            char c = peek();
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                advance();
            } else if (c == '/' && peek(1) == '/') {
                while (!atEnd() && peek() != '\n') advance();
            } else if (c == '/' && peek(1) == '*') {
                int start = line;
                pos += 2;
                while (!atEnd() && !(peek() == '*' && peek(1) == '/')) advance();
                if (atEnd()) throw MclError(start, "comment is never closed");
                pos += 2;
            } else {
                return;
            }
        }
    }

    Token next() {
        if (atEnd()) return {Tok::End, "", line};
        char c = peek();
        if (isLetter(c)) return name();
        if (isDigit(c)) return number();
        if (c == '"') return stringLiteral();
        if (c == '\'') return charLiteral();
        return symbol();
    }

    Token name() {
        std::size_t start = pos;
        while (isNameChar(peek())) ++pos;
        std::string text = source.substr(start, pos - start);
        auto found = keywords.find(text);
        return {found == keywords.end() ? Tok::Ident : found->second, text, line};
    }

    Token number() {
        std::size_t start = pos;
        Tok kind = Tok::IntLit;
        while (isDigit(peek())) ++pos;
        if (peek() == '.') {
            kind = Tok::FloatLit;
            ++pos;
            if (!isDigit(peek())) throw MclError(line, "expected a digit after the decimal point");
            while (isDigit(peek())) ++pos;
        }
        if (peek() == 'e' || peek() == 'E') {
            kind = Tok::FloatLit;
            ++pos;
            if (peek() == '+' || peek() == '-') ++pos;
            if (!isDigit(peek())) throw MclError(line, "expected a digit in the exponent");
            while (isDigit(peek())) ++pos;
        }
        if (isNameChar(peek())) throw MclError(line, "a name can't start with a digit");
        return {kind, source.substr(start, pos - start), line};
    }

    // Reads one character of a literal, resolving escapes.
    char literalChar(const char* unclosed) {
        if (atEnd() || peek() == '\n') throw MclError(line, unclosed);
        char c = advance();
        if (c != '\\') return c;
        if (atEnd() || peek() == '\n') throw MclError(line, unclosed);
        switch (char escape = advance()) {
            case 'n': return '\n';
            case 't': return '\t';
            case '\\': case '\'': case '"': return escape;
            default: throw MclError(line, std::string("unknown escape '\\") + escape + "'");
        }
    }

    Token stringLiteral() {
        ++pos;
        std::string text;
        while (peek() != '"' || atEnd()) text += literalChar("string is never closed");
        ++pos;
        return {Tok::StringLit, text, line};
    }

    Token charLiteral() {
        ++pos;
        if (peek() == '\'') throw MclError(line, "empty character literal");
        std::string text(1, literalChar("character literal is never closed"));
        if (!match('\'')) throw MclError(line, "character literal must hold one character");
        return {Tok::CharLit, text, line};
    }

    Token symbol() {
        char c = advance();
        auto either = [&](char second, Tok pair, Tok single) {
            return match(second) ? Token{pair, std::string{c, second}, line}
                                 : Token{single, std::string(1, c), line};
        };
        switch (c) {
            case '+': return either('=', Tok::PlusAssign, Tok::Plus);
            case '-': return either('=', Tok::MinusAssign, Tok::Minus);
            case '*': return either('=', Tok::StarAssign, Tok::Star);
            case '/': return either('=', Tok::SlashAssign, Tok::Slash);
            case '%': return either('=', Tok::PercentAssign, Tok::Percent);
            case '=': return either('=', Tok::Equal, Tok::Assign);
            case '!': return either('=', Tok::NotEqual, Tok::Not);
            case '<': return {Tok::Less, "<", line};
            case '>': return {Tok::Greater, ">", line};
            case ',': return {Tok::Comma, ",", line};
            case ';': return {Tok::Semicolon, ";", line};
            case '(': return {Tok::LeftParen, "(", line};
            case ')': return {Tok::RightParen, ")", line};
            case '{': return {Tok::LeftBrace, "{", line};
            case '}': return {Tok::RightBrace, "}", line};
            case '&':
                if (match('&')) return {Tok::And, "&&", line};
                throw MclError(line, "expected '&&'");
            case '|':
                if (match('|')) return {Tok::Or, "||", line};
                throw MclError(line, "expected '||'");
            default: break;
        }
        if (c >= ' ' && c <= '~') {
            throw MclError(line, std::string("unexpected character '") + c + "'");
        }
        throw MclError(line, "unexpected byte " + std::to_string(static_cast<unsigned char>(c)));
    }
};

}  // namespace

std::vector<Token> tokenize(const std::string& source) { return Lexer(source).run(); }

const char* describe(Tok kind) {
    switch (kind) {
        case Tok::Program: return "'program'";
        case Tok::Int: return "'int'";
        case Tok::Float: return "'float'";
        case Tok::Bool: return "'bool'";
        case Tok::Char: return "'char'";
        case Tok::String: return "'string'";
        case Tok::If: return "'if'";
        case Tok::Else: return "'else'";
        case Tok::Print: return "'print'";
        case Tok::Ident: return "a name";
        case Tok::IntLit: return "an integer";
        case Tok::FloatLit: return "a decimal number";
        case Tok::BoolLit: return "true or false";
        case Tok::CharLit: return "a character";
        case Tok::StringLit: return "a string";
        case Tok::Plus: return "'+'";
        case Tok::Minus: return "'-'";
        case Tok::Star: return "'*'";
        case Tok::Slash: return "'/'";
        case Tok::Percent: return "'%'";
        case Tok::Assign: return "'='";
        case Tok::PlusAssign: return "'+='";
        case Tok::MinusAssign: return "'-='";
        case Tok::StarAssign: return "'*='";
        case Tok::SlashAssign: return "'/='";
        case Tok::PercentAssign: return "'%='";
        case Tok::Equal: return "'=='";
        case Tok::NotEqual: return "'!='";
        case Tok::Less: return "'<'";
        case Tok::Greater: return "'>'";
        case Tok::And: return "'&&'";
        case Tok::Or: return "'||'";
        case Tok::Not: return "'!'";
        case Tok::Comma: return "','";
        case Tok::Semicolon: return "';'";
        case Tok::LeftParen: return "'('";
        case Tok::RightParen: return "')'";
        case Tok::LeftBrace: return "'{'";
        case Tok::RightBrace: return "'}'";
        case Tok::End: return "the end of the file";
    }
    return "?";
}
