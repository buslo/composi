#include "../groups.hpp"
#include "../rule.hpp"

#include <vector>

namespace lint {

namespace {

std::vector<Violation> check(SourceFile const &file) {
    std::vector<Violation> found;
    for (Group const &group : find_groups(file)) {
        bool const has_fields = file.tokens[group.open].text == "{" && file.tokens[group.open + 1].text == ".";
        if (has_fields && !is_split(file, group) && !is_operand(file, group.open)) {
            found.push_back(file.violation(split_fields.name, file.tokens[group.open], "Put each field on its own line."));
            split(file, group, found.back());
        }
    }
    return found;
}

} // namespace

Rule const split_fields{
    .name = "split-fields",
    .description = "A struct initializer with two or more fields has one on each line.",
    .check_file = check,
};

} // namespace lint
