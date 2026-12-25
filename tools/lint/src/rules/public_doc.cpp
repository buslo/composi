#include "../rule.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace lint {

namespace {

/// The first token of the declaration that has `keyword` at `i`, which can start with `template <...>`.
std::size_t start_of(SourceFile const &file,
                     std::size_t i) {
    while (i > 0) {
        std::string_view const before = file.tokens[i - 1].text;
        if (before == ";" || before == "}" || before == "{" || file.tokens[i - 1].kind == TokenKind::Include) {
            break;
        }
        --i;
    }
    return i;
}

std::vector<Violation> check(SourceFile const &file) {
    if (!file.path.contains("/include/") || !file.is_in("packages/") || file.path.contains("/platform/")) {
        return {};
    }
    std::vector<Violation> found;
    std::vector<std::size_t> ends; // of the open namespaces
    for (std::size_t i = 0; i < file.tokens.size(); ++i) {
        std::string_view const word = file.tokens[i].text;
        if (word == "{") {
            std::size_t const start = start_of(file, i);
            bool const is_namespace = std::ranges::any_of(file.tokens.begin() + static_cast<long>(start), file.tokens.begin() + static_cast<long>(i), [](Token const &token) {
                return token.text == "namespace";
            });
            bool const is_detail = is_namespace && file.tokens[i - 1].text == "detail";
            if (!is_namespace || is_detail) {
                i = file.pair[i]; // not public, or already inside a type
                if (i >= file.tokens.size()) {
                    break;
                }
            }
            continue;
        }
        if ((word != "struct" && word != "class" && word != "enum") || (i > 0 && (file.tokens[i - 1].text == "enum" || file.tokens[i - 1].text == "<" || file.tokens[i - 1].text == ","))) {
            continue;
        }
        std::size_t end = i;
        while (end < file.tokens.size() && file.tokens[end].text != "{" && file.tokens[end].text != ";" && file.tokens[end].text != "(") {
            ++end;
        }
        if (end == file.tokens.size() || file.tokens[end].text != "{") {
            continue; // only a declaration
        }
        int const line = file.tokens[start_of(file, i)].line;
        bool const has_doc = std::ranges::any_of(file.comments, [&](Token const &comment) {
            return comment.line == line - 1 && comment.text.starts_with("///");
        });
        if (!has_doc) {
            std::size_t const name = word == "enum" && file.tokens[i + 1].text == "class" ? i + 2 : i + 1;
            found.push_back(file.violation(public_doc.name, file.tokens[i], "Say what " + std::string(file.tokens[name].text) + " is for, in a `///` comment."));
        }
    }
    return found;
}

} // namespace

Rule const public_doc{
    .name = "public-doc",
    .description = "Each public type of a package has a `///` comment.",
    .check_file = check,
};

} // namespace lint
