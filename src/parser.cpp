#include "parser.h"

#include <algorithm>
#include <charconv>
#include <initializer_list>

#include "error.h"

namespace {

// Later stages walk the tree recursively, so its depth has to be limited or a
// hostile program could overflow the stack.
constexpr int maxNesting = 200;
constexpr int maxExprHeight = 1000;

class Parser {
public:
    explicit Parser(const std::vector<Token>& tokens) : tokens(tokens) {}

    // Prog ::= PROGRAM IDENT CompStmt
    Program program() {
        expect(Tok::Program, "at the start");
        std::string name = expect(Tok::Ident, "after 'program'").text;
        if (!at(Tok::LeftBrace)) fail("expected '{' after the program name");
        StmtPtr body = statement();
        if (!at(Tok::End)) fail("expected the program to end here");
        return {std::move(name), std::move(body)};
    }

private:
    const std::vector<Token>& tokens;
    std::size_t pos = 0;
    int nesting = 0;

    struct NestingGuard {
        explicit NestingGuard(Parser& p) : parser(p) {
            if (++parser.nesting > maxNesting) {
                --parser.nesting;
                throw MclError(parser.peek().line, "code is nested too deeply");
            }
        }
        ~NestingGuard() { --parser.nesting; }
        NestingGuard(const NestingGuard&) = delete;
        NestingGuard& operator=(const NestingGuard&) = delete;
        Parser& parser;
    };

    const Token& peek() const { return tokens[pos]; }
    bool at(Tok kind) const { return peek().kind == kind; }
    bool atAny(std::initializer_list<Tok> kinds) const {
        for (Tok kind : kinds) {
            if (at(kind)) return true;
        }
        return false;
    }
    const Token& take() { return at(Tok::End) ? tokens[pos] : tokens[pos++]; }

    [[noreturn]] void fail(const std::string& message) const {
        throw MclError(peek().line, message + ", but found " + describe(peek().kind));
    }
    const Token& expect(Tok kind, const std::string& where) {
        if (!at(kind)) fail(std::string("expected ") + describe(kind) + " " + where);
        return take();
    }

    // Stmt ::= DeclStmt | ControlStmt | CompStmt
    StmtPtr statement() {
        NestingGuard guard(*this);
        int line = peek().line;
        switch (peek().kind) {
            case Tok::Int: return declaration(line, Type::Int);
            case Tok::Float: return declaration(line, Type::Float);
            case Tok::Bool: return declaration(line, Type::Bool);
            case Tok::Char: return declaration(line, Type::Char);
            case Tok::String: return declaration(line, Type::String);
            case Tok::Ident: return assignment(line);
            case Tok::Print: return print(line);
            case Tok::If: return ifStatement(line);
            case Tok::LeftBrace: return block(line);
            default: fail("expected a statement");
        }
    }

    template <typename Node>
    static StmtPtr make(int line, Node node) {
        return std::make_unique<Stmt>(Stmt{line, std::move(node)});
    }

    // DeclStmt ::= ( INT | FLOAT | BOOL | CHAR | STRING ) VarList ;
    // VarList ::= Var [= Expr] { , Var [= Expr] }
    StmtPtr declaration(int line, Type type) {
        Declaration declaration{type, {}};
        do {
            take();  // The type name, then each comma.
            const Token& name = expect(Tok::Ident, "in the declaration");
            ExprPtr initial;
            if (at(Tok::Assign)) {
                take();
                initial = expression();
            }
            declaration.variables.push_back({name.line, name.text, std::move(initial)});
        } while (at(Tok::Comma));
        expect(Tok::Semicolon, "after the declaration");
        return make(line, std::move(declaration));
    }

    // AssgnStmt ::= Var ( = | += | -= | *= | /= | %= ) Expr
    StmtPtr assignment(int line) {
        std::string name = take().text;
        std::optional<Tok> op;
        switch (peek().kind) {
            case Tok::Assign: break;
            case Tok::PlusAssign: op = Tok::Plus; break;
            case Tok::MinusAssign: op = Tok::Minus; break;
            case Tok::StarAssign: op = Tok::Star; break;
            case Tok::SlashAssign: op = Tok::Slash; break;
            case Tok::PercentAssign: op = Tok::Percent; break;
            default: fail("expected an assignment after '" + name + "'");
        }
        take();
        ExprPtr value = expression();
        expect(Tok::Semicolon, "after the assignment");
        return make(line, Assignment{std::move(name), op, std::move(value)});
    }

    // PrintStmt ::= PRINT ( ExprList )
    StmtPtr print(int line) {
        take();
        expect(Tok::LeftParen, "after 'print'");
        Print print;
        print.values.push_back(expression());
        while (at(Tok::Comma)) {
            take();
            print.values.push_back(expression());
        }
        expect(Tok::RightParen, "after the values to print");
        expect(Tok::Semicolon, "after 'print(...)'");
        return make(line, std::move(print));
    }

    // IfStmt ::= IF ( Expr ) Stmt [ ELSE Stmt ]
    StmtPtr ifStatement(int line) {
        take();
        expect(Tok::LeftParen, "after 'if'");
        ExprPtr condition = expression();
        expect(Tok::RightParen, "after the condition");
        StmtPtr thenBranch = statement();
        StmtPtr elseBranch;
        if (at(Tok::Else)) {
            take();
            elseBranch = statement();
        }
        return make(line, If{std::move(condition), std::move(thenBranch), std::move(elseBranch)});
    }

    // CompStmt ::= '{' StmtList '}'
    StmtPtr block(int line) {
        take();
        Block block;
        do {
            block.statements.push_back(statement());
        } while (!at(Tok::RightBrace));
        take();
        return make(line, std::move(block));
    }

    ExprPtr makeBinary(const Token& op, ExprPtr left, ExprPtr right) {
        int height = 1 + std::max(left->height, right->height);
        if (height > maxExprHeight) throw MclError(op.line, "expression is too long");
        return std::make_unique<Expr>(
            Expr{op.line, height, Binary{op.kind, std::move(left), std::move(right)}});
    }

    using Rule = ExprPtr (Parser::*)();

    // Rule { op Rule }, grouping to the left.
    ExprPtr leftAssociative(Rule operand, std::initializer_list<Tok> ops) {
        ExprPtr left = (this->*operand)();
        while (atAny(ops)) {
            const Token& op = take();
            left = makeBinary(op, std::move(left), (this->*operand)());
        }
        return left;
    }

    // Rule [ op Rule ]. The grammar doesn't allow chains such as a < b < c.
    ExprPtr nonAssociative(Rule operand, std::initializer_list<Tok> ops) {
        ExprPtr left = (this->*operand)();
        if (!atAny(ops)) return left;
        const Token& op = take();
        left = makeBinary(op, std::move(left), (this->*operand)());
        if (atAny(ops)) {
            throw MclError(peek().line, "comparisons can't be chained; use '&&' or parentheses");
        }
        return left;
    }

    ExprPtr expression() {
        NestingGuard guard(*this);
        return leftAssociative(&Parser::andExpr, {Tok::Or});
    }
    ExprPtr andExpr() { return leftAssociative(&Parser::equalExpr, {Tok::And}); }
    ExprPtr equalExpr() { return nonAssociative(&Parser::relExpr, {Tok::Equal, Tok::NotEqual}); }
    ExprPtr relExpr() { return nonAssociative(&Parser::addExpr, {Tok::Less, Tok::Greater}); }
    ExprPtr addExpr() { return leftAssociative(&Parser::multExpr, {Tok::Plus, Tok::Minus}); }
    ExprPtr multExpr() {
        return leftAssociative(&Parser::unaryExpr, {Tok::Star, Tok::Slash, Tok::Percent});
    }

    // UnaryExpr ::= [ - | + | ! ] PrimaryExpr
    ExprPtr unaryExpr() {
        if (!atAny({Tok::Minus, Tok::Plus, Tok::Not})) return primary();
        const Token& op = take();
        ExprPtr operand = primary();
        int height = 1 + operand->height;
        return std::make_unique<Expr>(Expr{op.line, height, Unary{op.kind, std::move(operand)}});
    }

    // PrimaryExpr ::= IDENT | literal | ( Expr )
    ExprPtr primary() {
        if (at(Tok::LeftParen)) {
            take();
            ExprPtr inner = expression();
            expect(Tok::RightParen, "to close the parenthesis");
            return inner;
        }
        const Token& token = peek();
        auto leaf = [&](auto node) {
            take();
            return std::make_unique<Expr>(Expr{token.line, 1, std::move(node)});
        };
        switch (token.kind) {
            case Tok::Ident: return leaf(Variable{token.text});
            case Tok::IntLit: return leaf(number<std::int64_t>(token));
            case Tok::FloatLit: return leaf(number<double>(token));
            case Tok::BoolLit: return leaf(Value(token.text == "true"));
            case Tok::CharLit: return leaf(Value(token.text[0]));
            case Tok::StringLit: return leaf(Value(token.text));
            default: fail("expected a value");
        }
    }

    template <typename T>
    static Value number(const Token& token) {
        T result{};
        const char* end = token.text.data() + token.text.size();
        if (std::from_chars(token.text.data(), end, result).ec != std::errc()) {
            throw MclError(token.line, "number is out of range: " + token.text);
        }
        return Value(result);
    }
};

}  // namespace

Program parse(const std::vector<Token>& tokens) { return Parser(tokens).program(); }
