#pragma once

#include <string>

enum class Tok {
    // Keywords
    Program, Int, Float, Bool, Char, String, If, Else, Print,
    // Names and literals
    Ident, IntLit, FloatLit, BoolLit, CharLit, StringLit,
    // Operators
    Plus, Minus, Star, Slash, Percent,
    Assign, PlusAssign, MinusAssign, StarAssign, SlashAssign, PercentAssign,
    Equal, NotEqual, Less, Greater, And, Or, Not,
    // Punctuation
    Comma, Semicolon, LeftParen, RightParen, LeftBrace, RightBrace,
    End,
};

struct Token {
    Tok kind;
    std::string text;  // For char and string literals, the value with escapes resolved.
    int line;
};

// How a token kind is written in source, for messages.
const char* describe(Tok kind);
