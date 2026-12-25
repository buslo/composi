#include "../groups.hpp"
#include "../rule.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <string_view>
#include <vector>

namespace lint {

namespace {

/// The `{` of each item, or nothing if an item is not a list.
std::vector<std::size_t> lists_in(SourceFile const &file, Group const &group) {
    std::vector<std::size_t> starts{group.open + 1};
    for (std::size_t const comma : group.commas) {
        starts.push_back(comma + 1);
    }
    bool const all = std::ranges::all_of(starts, [&](std::size_t start) {
        std::size_t const end = file.pair[start];
        return file.tokens[start].text == "{" && end > start + 1 && end < group.close && (end + 1 == group.close || file.tokens[end + 1].text == ",");
    });
    return all ? starts : std::vector<std::size_t>{};
}

/// True for a list that looks like a point, a size, or a color: `{0, 0}` or `{right - left, height}`.
/// Without its types, `Rect{{0, 0}, {20, 10}}` is the same as a vector of pairs, so such a list can stay on one line.
bool is_geometry(SourceFile const &file, std::vector<std::size_t> const &lists) {
    if (lists.size() > 2) {
        return false;
    }
    bool has_number = false;
    for (std::size_t const open : lists) {
        std::size_t members = 1;
        for (std::size_t i = open + 1; i < file.pair[open]; ++i) {
            Token const &token = file.tokens[i];
            bool const is_member = token.text == "." && (file.tokens[i - 1].text == "{" || file.tokens[i - 1].text == ",");
            if (token.kind == TokenKind::Text || token.text == "{" || token.text == "[" || is_member) {
                return false;
            }
            has_number = has_number || std::isdigit(static_cast<unsigned char>(token.text[0])) != 0 || token.text == "(";
            members += token.text == "," ? 1 : 0;
            i = token.text == "(" ? file.pair[i] : i;
        }
        if (lists.size() == 2 && members != 2) {
            return false;
        }
    }
    return lists.size() == 1 || has_number;
}

std::vector<Violation> check(SourceFile const &file) {
    std::vector<Violation> found;
    for (Group const &group : find_groups(file, 1)) {
        if (file.tokens[group.open].text != "{") {
            continue;
        }
        std::vector<std::size_t> const lists = lists_in(file, group);
        if (lists.empty() || is_geometry(file, lists)) {
            continue;
        }
        // `Toolbar{{{...}, {...}}}` and `std::array{{{...}, {...}}}`: only the inner list needs the lines.
        bool const is_wrapper = lists.size() == 1 && file.tokens[lists[0] + 1].text == "{";
        if (!is_split(file, group) && !is_wrapper && !is_operand(file, group.open)) {
            found.push_back(file.violation(split_lists.name, file.tokens[group.open], "This list holds lists, so put each item on its own line."));
            split(file, group, found.back());
        }
    }
    return found;
}

} // namespace

Rule const split_lists{
    .name = "split-lists",
    .description = "A list of lists, such as a map, has one item on each line.",
    .check_file = check,
};

} // namespace lint
