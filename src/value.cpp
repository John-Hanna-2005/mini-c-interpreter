#include "value.h"

#include <charconv>
#include <cmath>

namespace {

// Repeating `s += s` doubles the length, so without a limit a short program
// could use up all memory.
constexpr std::size_t maxStringLength = 1 << 20;

Value checkedFloat(double result) {
    if (!std::isfinite(result)) throw ValueError("float result is out of range");
    return Value(result);
}

Value intArithmetic(Tok op, std::int64_t a, std::int64_t b) {
    std::int64_t result = 0;
    bool overflow = false;
    switch (op) {
        case Tok::Plus: overflow = __builtin_add_overflow(a, b, &result); break;
        case Tok::Minus: overflow = __builtin_sub_overflow(a, b, &result); break;
        case Tok::Star: overflow = __builtin_mul_overflow(a, b, &result); break;
        default:
            if (b == 0) throw ValueError("division by zero");
            // INT64_MIN / -1 overflows and traps on x86, even for the remainder.
            if (b == -1) {
                if (op == Tok::Slash) overflow = __builtin_sub_overflow(std::int64_t{0}, a, &result);
            } else {
                result = op == Tok::Slash ? a / b : a % b;
            }
    }
    if (overflow) throw ValueError("integer overflow");
    return Value(result);
}

Value floatArithmetic(Tok op, double a, double b) {
    switch (op) {
        case Tok::Plus: return checkedFloat(a + b);
        case Tok::Minus: return checkedFloat(a - b);
        case Tok::Star: return checkedFloat(a * b);
        default:
            if (b == 0) throw ValueError("division by zero");
            return checkedFloat(a / b);
    }
}

template <typename T>
Value compare(Tok op, const T& a, const T& b) {
    switch (op) {
        case Tok::Equal: return Value(a == b);
        case Tok::NotEqual: return Value(a != b);
        case Tok::Less: return Value(a < b);
        default: return Value(a > b);
    }
}

std::string quote(Tok op) { return describe(op); }

}  // namespace

const char* typeName(Type type) {
    switch (type) {
        case Type::Int: return "int";
        case Type::Float: return "float";
        case Type::Bool: return "bool";
        case Type::Char: return "char";
        case Type::String: return "string";
    }
    return "?";
}

double Value::asDouble() const {
    if (auto integer = std::get_if<std::int64_t>(&data)) return static_cast<double>(*integer);
    return std::get<double>(data);
}

bool Value::asBool(const char* where) const {
    if (auto value = std::get_if<bool>(&data)) return *value;
    throw ValueError(std::string(where) + " must be bool, not " + typeName(type()));
}

std::string Value::toString() const {
    switch (type()) {
        case Type::Int: return std::to_string(std::get<std::int64_t>(data));
        case Type::Bool: return std::get<bool>(data) ? "true" : "false";
        case Type::Char: return std::string(1, std::get<char>(data));
        case Type::String: return std::get<std::string>(data);
        case Type::Float: break;
    }
    // Shortest text that reads back as the same number, always shown as a float.
    char buffer[32];
    auto end = std::to_chars(buffer, buffer + sizeof buffer, std::get<double>(data)).ptr;
    std::string text(buffer, end);
    return text.find_first_of(".e") == std::string::npos ? text + ".0" : text;
}

Value Value::convertTo(Type target) const {
    if (type() == target) return *this;
    if (type() == Type::Int && target == Type::Float) return Value(asDouble());
    if (type() == Type::Float && target == Type::Int) {
        double truncated = std::trunc(asDouble());
        // Both limits are exact doubles. Converting anything outside them is undefined.
        if (truncated < -0x1p63 || truncated >= 0x1p63) {
            throw ValueError("float is too large to store in an int");
        }
        return Value(static_cast<std::int64_t>(truncated));
    }
    throw ValueError(std::string("can't store ") + typeName(type()) + 
                     (target == Type::Int ? " in an " : " in a ") + typeName(target) + " variable");
}

Value Value::unary(Tok op, const Value& operand) {
    if (op == Tok::Not) return Value(!operand.asBool("operand of '!'"));
    if (!operand.isNumber()) {
        throw ValueError("can't apply " + quote(op) + " to " + typeName(operand.type()));
    }
    if (op == Tok::Plus) return operand;
    if (operand.type() == Type::Float) return Value(-operand.asDouble());
    return intArithmetic(Tok::Minus, 0, std::get<std::int64_t>(operand.data));
}

Value Value::binary(Tok op, const Value& left, const Value& right) {
    const Type a = left.type(), b = right.type();
    const bool numbers = left.isNumber() && right.isNumber();
    const bool ints = a == Type::Int && b == Type::Int;
    const bool equality = op == Tok::Equal || op == Tok::NotEqual;

    if (equality || op == Tok::Less || op == Tok::Greater) {
        if (numbers && !ints) return compare(op, left.asDouble(), right.asDouble());
        if (a == b && (equality || a != Type::Bool)) return compare(op, left.data, right.data);
    } else if (op == Tok::Percent) {
        if (ints) return intArithmetic(op, std::get<std::int64_t>(left.data), std::get<std::int64_t>(right.data));
    } else if (ints) {
        return intArithmetic(op, std::get<std::int64_t>(left.data), std::get<std::int64_t>(right.data));
    } else if (numbers) {
        return floatArithmetic(op, left.asDouble(), right.asDouble());
    } else if (op == Tok::Plus) {
        auto isText = [](Type t) { return t == Type::Char || t == Type::String; };
        if (isText(a) && isText(b)) {
            std::string joined = left.toString() + right.toString();
            if (joined.size() > maxStringLength) throw ValueError("string is too long");
            return Value(std::move(joined));
        }
    }
    throw ValueError("can't use " + quote(op) + " with " + typeName(a) + " and " + typeName(b));
}
