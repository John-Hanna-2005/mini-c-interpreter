#pragma once

#include <string>
#include <vector>

#include "token.h"

// Splits source text into tokens, ending with Tok::End. Throws MclError.
std::vector<Token> tokenize(const std::string& source);
