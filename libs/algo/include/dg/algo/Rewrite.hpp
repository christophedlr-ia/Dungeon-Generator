#pragma once

#include "dg/core/Rng.hpp"

#include <string>
#include <vector>

namespace dg {

// L-systems and generative grammars: a symbol becomes one of the texts, all
// equally likely.
struct Rule {
    char symbol;
    std::vector<std::string> texts;
};

// One generation: rewrites all the symbols which have a rule, and tells whether
// there were any.
bool rewrite(std::string& text, const std::vector<Rule>& rules, Rng& rng);

} // namespace dg
