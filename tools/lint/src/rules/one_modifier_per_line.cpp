#include "../rule.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <vector>

namespace lint {

namespace {

/// True if the `|` at `i` adds a modifier, such as `| Padding{8}`. A flag, such as `| NSWindowStyleMaskTitled`, has no brace.
bool adds_modifier(SourceFile const &file,
                   std::size_t i) {
    return i + 2 < file.tokens.size() && file.tokens[i].text == "|" && std::isupper(static_cast<unsigned char>(file.tokens[i + 1].text[0])) != 0 && file.tokens[i + 2].text == "{";
}

std::vector<Violation> check(SourceFile const &file) {
    std::vector<Violation> found;
    for (std::size_t i = 1; i < file.tokens.size(); ++i) {
        if (file.tokens[i].text != "|") {
            continue;
        }
        // Collects the `|` of one chain, which all have the same brackets around them.
        std::vector<std::size_t> chain;
        bool has_modifier = false;
        std::size_t at = i;
        while (at < file.tokens.size()) {
            auto const &token = file.tokens[at];
            if (token.text == "|") {
                chain.push_back(at);
                has_modifier = has_modifier || adds_modifier(file, at);
            } else if (token.text == ";" || token.text == "," || token.text == ")" || token.text == "}" || token.text == "]" || token.text == "?" || token.text == ":") {
                break;
            } else if (file.pair[at] < file.tokens.size()) {
                at = file.pair[at];
            }
            ++at;
        }
        // The brackets inside the chain can have their own chain, so the search continues there. This one is done after its first `|`.
        bool const is_first = [&] {
            for (std::size_t before = i; before-- > 0;) {
                auto const &text = file.tokens[before].text;
                if (text == "|") {
                    return false;
                }
                if (text == ";" || text == "," || text == "(" || text == "{" || text == "[" || text == "?" || text == ":") {
                    return true;
                }
                if (file.pair[before] < before) {
                    before = file.pair[before];
                }
            }
            return true;
        }();
        if (!is_first || !has_modifier || chain.size() < 2) {
            continue;
        }
        auto const starts_line = [&](std::size_t pipe) {
            return file.tokens[pipe].line != file.tokens[pipe - 1].line;
        };
        // The first one can follow a block: `}) | Padding{8}`. clang-format joins the others to it if it has a block too, so then it needs its own line.
        std::size_t const other = file.pair[chain.front() - 1];
        bool const after_block = other < chain.front() && file.tokens[other].line != file.tokens[chain.front()].line;
        if (after_block && std::all_of(chain.begin() + 1, chain.end(), starts_line)) {
            continue;
        }
        for (std::size_t const pipe : chain) {
            if (!starts_line(pipe)) {
                Violation one = file.violation(one_modifier_per_line.name, file.tokens[pipe], "Put each modifier on its own line.");
                one.fix.push_back({file.tokens[pipe].offset, "\n"});
                found.push_back(std::move(one));
            }
        }
    }
    return found;
}

} // namespace

Rule const one_modifier_per_line{
    .name = "one-modifier-per-line",
    .description = "A chain with two or more modifiers has one on each line. The first one can follow a `})`.",
    .check_file = check,
};

} // namespace lint
