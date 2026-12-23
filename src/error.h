#pragma once

#include <stdexcept>
#include <string>

// Any problem in the user's program. `line` is where it was found.
struct MclError : std::runtime_error {
    MclError(int line, const std::string& message) : std::runtime_error(message), line(line) {}
    int line;
};
