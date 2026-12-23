#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

#include "error.h"
#include "interpreter.h"
#include "lexer.h"
#include "parser.h"

namespace {

constexpr const char* usage =
    "usage: mcl [--tokens] FILE\n"
    "  FILE      program to run, or - for standard input\n"
    "  --tokens  print the tokens instead of running the program\n";

bool readAll(const std::string& path, std::string& text) {
    std::ifstream file;
    if (path != "-") {
        file.open(path, std::ios::binary);
        if (!file) return false;
    }
    std::istream& in = path == "-" ? std::cin : file;
    text.assign(std::istreambuf_iterator<char>(in), {});
    return !in.bad();
}

}  // namespace

// Exit codes: 0 success, 1 error in the program, 2 bad usage or unreadable file.
int main(int argc, char** argv) {
    bool tokensOnly = argc == 3 && std::string(argv[1]) == "--tokens";
    if (argc != 2 && !tokensOnly) {
        std::cerr << usage;
        return 2;
    }
    std::string source;
    if (!readAll(argv[argc - 1], source)) {
        std::cerr << "mcl: can't read " << argv[argc - 1] << '\n';
        return 2;
    }

    const char* stage = "Syntax error";
    try {
        auto tokens = tokenize(source);
        if (tokensOnly) {
            for (const auto& token : tokens) {
                std::cout << token.line << ": " << describe(token.kind);
                if (token.kind >= Tok::Ident && token.kind <= Tok::StringLit) {
                    std::cout << " (" << token.text << ')';
                }
                std::cout << '\n';
            }
            return 0;
        }
        Program program = parse(tokens);
        stage = "Run-time error";
        run(program, std::cout);
    } catch (const MclError& error) {
        std::cout.flush();
        std::cerr << error.line << ": " << stage << ": " << error.what() << '\n';
        return 1;
    }
    return 0;
}
