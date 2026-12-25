#include "../rule.hpp"

#include <algorithm>
#include <array>
#include <string_view>
#include <vector>

namespace lint {

namespace {

std::vector<Violation> check(SourceFile const &file) {
    constexpr std::array<std::string_view, 11> starts{"(", ",", ";", "{", "}", "<", "static", "inline", "constexpr", "extern", "return"};
    std::vector<Violation> found;
    for (std::size_t i = 1; i + 1 < file.tokens.size(); ++i) {
        if (file.tokens[i].text == "const" && file.tokens[i + 1].kind == TokenKind::Word && std::ranges::contains(starts, file.tokens[i - 1].text)) {
            found.push_back(file.violation(const_after_type.name, file.tokens[i], "Write const after the type: `int const`."));
        }
    }
    return found;
}

} // namespace

Rule const const_after_type{
    .name = "const-after-type",
    .description = "const comes after the type: `std::string const &name`.",
    .check_file = check,
};

} // namespace lint
