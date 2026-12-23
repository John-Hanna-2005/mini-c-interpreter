#include "interpreter.h"

#include <ostream>
#include <unordered_map>

#include "error.h"

namespace {

template <typename... Fs> struct Overloaded : Fs... { using Fs::operator()...; };
template <typename... Fs> Overloaded(Fs...) -> Overloaded<Fs...>;

struct Slot {
    Type type;
    std::optional<Value> value;  // Empty until the first assignment.
};

class Interpreter {
public:
    explicit Interpreter(std::ostream& out) : out(out) {}

    void execute(const Stmt& stmt) {
        std::visit(Overloaded{
            [&](const Declaration& node) { declare(node); },
            [&](const Assignment& node) { assign(node, stmt.line); },
            [&](const Print& node) { print(node); },
            [&](const If& node) {
                bool condition = at(node.condition->line, [&] {
                    return evaluate(*node.condition).asBool("the 'if' condition");
                });
                if (condition) inNewScope([&] { execute(*node.thenBranch); });
                else if (node.elseBranch) inNewScope([&] { execute(*node.elseBranch); });
            },
            [&](const Block& node) {
                inNewScope([&] { for (const auto& child : node.statements) execute(*child); });
            },
        }, stmt.node);
    }

private:
    std::ostream& out;
    std::vector<std::unordered_map<std::string, Slot>> scopes;

    // Values don't know where they are in the source, so add the line here.
    template <typename F>
    static auto at(int line, F action) -> decltype(action()) {
        try {
            return action();
        } catch (const ValueError& error) {
            throw MclError(line, error.what());
        }
    }

    // An error ends the run, so there's no need to unwind the scope on a throw.
    template <typename F>
    void inNewScope(F body) {
        scopes.emplace_back();
        body();
        scopes.pop_back();
    }

    Slot& find(const std::string& name, int line) {
        for (auto scope = scopes.rbegin(); scope != scopes.rend(); ++scope) {
            auto found = scope->find(name);
            if (found != scope->end()) return found->second;
        }
        throw MclError(line, "variable '" + name + "' is not declared");
    }

    const Value& read(const std::string& name, int line) {
        const Slot& slot = find(name, line);
        if (!slot.value) throw MclError(line, "variable '" + name + "' has no value yet");
        return *slot.value;
    }

    void declare(const Declaration& node) {
        for (const auto& variable : node.variables) {
            if (scopes.back().count(variable.name)) {
                throw MclError(variable.line,
                               "variable '" + variable.name + "' is already declared here");
            }
            // Evaluated first, so `int x = x;` can't see the new x.
            Slot slot{node.type, std::nullopt};
            if (variable.initial) {
                Value value = evaluate(*variable.initial);
                slot.value = at(variable.line, [&] { return value.convertTo(node.type); });
            }
            scopes.back().emplace(variable.name, std::move(slot));
        }
    }

    void assign(const Assignment& node, int line) {
        Slot& slot = find(node.name, line);
        Value value = evaluate(*node.value);
        slot.value = at(line, [&] {
            if (node.op) value = Value::binary(*node.op, read(node.name, line), value);
            return value.convertTo(slot.type);
        });
    }

    void print(const Print& node) {
        // Built first, so an error in a later value doesn't leave half a line.
        std::string text;
        for (const auto& value : node.values) text += evaluate(*value).toString();
        out << text << '\n';
    }

    Value evaluate(const Expr& expr) {
        return std::visit(Overloaded{
            [&](const Value& value) { return value; },
            [&](const Variable& node) { return read(node.name, expr.line); },
            [&](const Unary& node) {
                Value operand = evaluate(*node.operand);
                return at(expr.line, [&] { return Value::unary(node.op, operand); });
            },
            [&](const Binary& node) { return binary(node, expr.line); },
        }, expr.node);
    }

    Value binary(const Binary& node, int line) {
        Value left = evaluate(*node.left);
        if (node.op == Tok::And || node.op == Tok::Or) {
            const char* where = node.op == Tok::And ? "operand of '&&'" : "operand of '||'";
            bool first = at(line, [&] { return left.asBool(where); });
            if (first == (node.op == Tok::Or)) return left;  // Short circuit.
            Value right = evaluate(*node.right);
            return Value(at(line, [&] { return right.asBool(where); }));
        }
        Value right = evaluate(*node.right);
        return at(line, [&] { return Value::binary(node.op, left, right); });
    }
};

}  // namespace

void run(const Program& program, std::ostream& out) { Interpreter(out).execute(*program.body); }
