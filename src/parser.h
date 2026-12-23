#pragma once

#include <vector>

#include "ast.h"
#include "token.h"

// Builds the syntax tree for a whole program. `tokens` must end with Tok::End.
// Throws MclError at the first mistake.
Program parse(const std::vector<Token>& tokens);
