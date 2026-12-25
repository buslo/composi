#include "../groups.hpp"
#include "../rule.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <string_view>
#include <vector>

namespace lint {

namespace {

constexpr std::size_t kMost = 2; // on one line

/// True if each item is a number, such as `Padding{12, 4, 12, 10}`.
bool has_only_numbers(SourceFile const &file, Group const &group) {
    return std::all_of(file.tokens.begin() + static_cast<long>(group.open) + 1, file.tokens.begin() + static_cast<long>(group.close), [](Token const &token) {
        return token.text == "," || token.text == "-" || token.text == "." || std::isdigit(static_cast<unsigned char>(token.text[0])) != 0;
    });
}

std::vector<Violation> check(SourceFile const &file) {
    std::vector<Violation> found;
    std::vector<Group> const lists = find_groups(file, 1);
    for (Group const &group : find_groups(file, kMost + 1)) {
        bool const is_lambda = group.open > 0 && file.tokens[group.open - 1].text == "]"; // its first parameter stays after the `(`
        bool const has_own_lines = (is_lambda || has_line_break(file, group.open)) && std::ranges::all_of(group.commas, [&](std::size_t comma) {
                                       return has_line_break(file, comma);
                                   });
        if (!has_own_lines && !has_only_numbers(file, group) && !has_parameters(file, group) && !is_operand(file, group.open)) {
            found.push_back(file.violation(many_arguments.name, file.tokens[group.open], "This has three or more arguments, so put each one on its own line."));
            split(file, group, found.back());
            // clang-format joins the call again if the lists around it stay on its line, such as `{"Text", {make(a, b, c, d)}}`.
            for (Group const &outer : lists) {
                std::string_view const before = file.tokens[outer.open - 1].text;
                bool const is_around = outer.open < group.open && outer.close > group.close && file.tokens[outer.open].line == file.tokens[group.open].line;
                if (is_around && file.tokens[outer.open].text == "{" && (before == "{" || before == ",")) {
                    split(file, outer, found.back());
                }
            }
        }
    }
    return found;
}

} // namespace

Rule const many_arguments{
    .name = "many-arguments",
    .description = "A call or a list with three or more arguments has one on each line.",
    .check_file = check,
};

} // namespace lint
