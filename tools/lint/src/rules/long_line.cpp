#include "../groups.hpp"
#include "../rule.hpp"

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <vector>

namespace lint {

namespace {

constexpr std::size_t kLimit = 100;

/// True if an item is a list with more than one line, and the items are not on their own lines. clang-format then moves the list far to the right.
bool holds_a_list(SourceFile const &file, Group const &group) {
    std::vector<std::size_t> before = group.commas;
    before.insert(before.begin(), group.open);
    bool const has_list = std::ranges::any_of(before, [&](std::size_t one) {
        std::size_t const start = one + 1;
        return file.tokens[start].text == "{" && file.pair[start] < file.tokens.size() && file.tokens[file.pair[start]].line != file.tokens[start].line;
    });
    return has_list && !std::ranges::all_of(before, [&](std::size_t one) {
               return has_line_break(file, one);
           });
}

std::vector<Violation> check(SourceFile const &file) {
    std::vector<int> long_lines;
    for (Token const &token : file.tokens) {
        bool const is_long = static_cast<std::size_t>(token.column) + token.text.size() - 1 > kLimit;
        if (is_long && token.kind != TokenKind::Include && !token.text.contains('\n') && (long_lines.empty() || long_lines.back() != token.line)) {
            long_lines.push_back(token.line);
        }
    }

    std::vector<Violation> found;
    std::vector<Group> const groups = find_groups(file);
    for (Group const &group : groups) {
        if (holds_a_list(file, group) && !is_operand(file, group.open)) {
            found.push_back(file.violation(long_line.name, file.tokens[group.open], "An item is a list with more than one line, so put each item on its own line."));
            split(file, group, found.back());
        }
    }
    if (!found.empty()) {
        return found; // the lines in these lists are shorter after the fix
    }
    int done = 0;
    for (Group const &group : groups) {
        if (has_parameters(file, group)) {
            continue; // for split-parameters
        }
        // The outer group is first. The next run finds the inner one, if the line is still too long.
        auto const comma = std::ranges::find_if(group.commas, [&](std::size_t one) {
            return file.tokens[one].line > done && !has_line_break(file, one) && std::ranges::binary_search(long_lines, file.tokens[one].line);
        });
        if (comma != group.commas.end() && !is_operand(file, group.open)) {
            found.push_back(file.violation(long_line.name, file.tokens[*comma], "This line has more than 100 characters, so put each argument on its own line."));
            split(file, group, found.back());
            done = file.tokens[*comma].line;
        }
    }
    return found;
}

} // namespace

Rule const long_line{
    .name = "long-line",
    .description = "A line with more than 100 characters has one argument on each line.",
    .check_file = check,
};

} // namespace lint
