#include "../groups.hpp"
#include "../rule.hpp"

#include <cstddef>
#include <vector>

namespace lint {

namespace {

std::vector<Violation> check(SourceFile const &file) {
    std::vector<Violation> found;
    for (Group const &group : find_groups(file)) {
        if (!has_parameters(file, group)) {
            continue;
        }
        for (std::size_t const comma : group.commas) {
            if (!has_line_break(file, comma)) {
                found.push_back(file.violation(split_parameters.name, file.tokens[comma + 1], "Put each parameter on its own line."));
                found.back().fix.push_back({file.tokens[comma + 1].offset, "\n"});
            }
        }
    }
    return found;
}

} // namespace

Rule const split_parameters{
    .name = "split-parameters",
    .description = "A function with two or more parameters has one on each line.",
    .check_file = check,
};

} // namespace lint
