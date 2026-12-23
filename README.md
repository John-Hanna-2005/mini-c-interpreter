# Mini-C Interpreter

[![CI](https://github.com/John-Hanna-2005/mini-c-interpreter/actions/workflows/ci.yml/badge.svg)](https://github.com/John-Hanna-2005/mini-c-interpreter/actions/workflows/ci.yml)

An interpreter for a small C-like language, written in C++17 with no dependencies. It has a hand-written lexer, a recursive descent parser and a tree-walking interpreter with run-time type checks.

I first built a Mini-C interpreter for a programming languages course in 2024 and no longer have that code. This is a new version from 2026, written from the same grammar with a different design.

```c
program grades {
    int exam = 88, project = 95;
    float average = (exam + project) / 2.0;
    char letter;

    if (average > 90) letter = 'A';
    else letter = 'B';

    print("Average: ", average, " (", letter, ")");
}
```

```
Average: 91.5 (A)
```

## Build and run

Needs `make` and GCC 11 or newer.

```bash
make
build/mcl examples/grades.mcl
build/mcl --tokens examples/grades.mcl   # show the lexer's output
```

## How it works

1. **Lexer** (`src/lexer.cpp`) turns source text into tokens.
2. **Parser** (`src/parser.cpp`) checks the grammar and builds a syntax tree (`src/ast.h`). It has one function per level of operator precedence.
3. **Interpreter** (`src/interpreter.cpp`) walks the tree. Values and their type rules are in `src/value.cpp`.

The whole program is parsed before any of it runs, so a syntax error on the last line never leaves half the output behind.

## The language

```
Program    ::= program NAME Block
Block      ::= { Statement { Statement } }
Statement  ::= Declare ; | Assign ; | Print ; | If | Block
Declare    ::= ( int | float | bool | char | string ) NAME [ = Expr ] { , NAME [ = Expr ] }
Assign     ::= NAME ( = | += | -= | *= | /= | %= ) Expr
Print      ::= print ( Expr { , Expr } )
If         ::= if ( Expr ) Statement [ else Statement ]
```

From lowest to highest precedence, the operators are `||`, `&&`, `== !=`, `< >`, `+ -`, `* / %`, and unary `- + !`.

The rules that aren't obvious from the grammar:

- `int` is 64-bit. Overflow is an error, not a wraparound.
- `int` and `float` convert to each other. Storing a `float` in an `int` drops the fraction.
- `+` joins strings and characters. No other mixed types are allowed.
- Conditions must be `bool`. `&&` and `||` skip the right side when the left side decides the result.
- Each block has its own scope, and an inner variable can hide an outer one.
- Reading a variable before it has a value is an error.
- Comparisons can't be chained, so `a < b < c` is a syntax error.

There are no loops or functions.

## Errors

Errors go to standard error with a line number, and the program stops with exit code 1.

```
4: Run-time error: division by zero
3: Syntax error: expected ';' after the declaration, but found 'print'
```

The interpreter is meant to be safe to run on bad input. Nesting depth, expression length and string size are limited, so a hostile program gets an error message instead of crashing the interpreter or using up all memory.

## Tests

```bash
make test       # compare every program in tests/cases with its expected output
make sanitize   # the same tests with AddressSanitizer and UBSan
```

## License

MIT
