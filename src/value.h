#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <variant>

#include "token.h"

// In the same order as the alternatives in Value::Data.
enum class Type { Int, Float, Bool, Char, String };

const char* typeName(Type type);

// An operation that isn't valid for its operands. The interpreter adds the line.
struct ValueError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

class Value {
public:
    using Data = std::variant<std::int64_t, double, bool, char, std::string>;

    explicit Value(Data data) : data(std::move(data)) {}

    Type type() const { return static_cast<Type>(data.index()); }
    bool isNumber() const { return type() == Type::Int || type() == Type::Float; }
    bool asBool(const char* where) const;
    std::string toString() const;

    // Converts for storage in a variable: numbers convert, everything else must match.
    Value convertTo(Type target) const;

    static Value unary(Tok op, const Value& operand);
    static Value binary(Tok op, const Value& left, const Value& right);

private:
    Data data;
    double asDouble() const;
};
