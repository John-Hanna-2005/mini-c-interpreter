#pragma once

#include <iosfwd>

#include "ast.h"

// Runs a program, writing its output to `out`. Throws MclError on a run-time error.
void run(const Program& program, std::ostream& out);
