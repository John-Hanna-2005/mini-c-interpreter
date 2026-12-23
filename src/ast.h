#pragma once

#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "value.h"

struct Expr;
using ExprPtr = std::unique_ptr<Expr>;

struct Variable { std::string name; };
struct Unary { Tok op; ExprPtr operand; };
struct Binary { Tok op; ExprPtr left, right; };

struct Expr {
    int line;
    int height;  // Longest path to a leaf. The parser limits it.
    std::variant<Value, Variable, Unary, Binary> node;
};

struct Stmt;
using StmtPtr = std::unique_ptr<Stmt>;

struct Declarator { int line; std::string name; ExprPtr initial; };  // `initial` may be null.
struct Declaration { Type type; std::vector<Declarator> variables; };
struct Assignment { std::string name; std::optional<Tok> op; ExprPtr value; };  // `op` for += etc.
struct Print { std::vector<ExprPtr> values; };
struct If { ExprPtr condition; StmtPtr thenBranch, elseBranch; };  // `elseBranch` may be null.
struct Block { std::vector<StmtPtr> statements; };

struct Stmt {
    int line;
    std::variant<Declaration, Assignment, Print, If, Block> node;
};

struct Program {
    std::string name;
    StmtPtr body;
};
