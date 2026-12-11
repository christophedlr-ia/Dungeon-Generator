#include "dg/algo/Rewrite.hpp"

#include <algorithm>
#include <utility>

namespace dg {

bool rewrite(std::string& text, const std::vector<Rule>& rules, Rng& rng)
{
    bool any = false;
    std::string next;
    for (const char c : text) {
        const auto rule = std::find_if(rules.begin(), rules.end(), [&](const Rule& r) { return r.symbol == c; });
        if (rule == rules.end()) {
            next += c;
        } else {
            next += rng.pick(rule->texts);
            any = true;
        }
    }
    text = std::move(next);
    return any;
}

} // namespace dg
