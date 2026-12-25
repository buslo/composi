#include "../rule.hpp"

#include <vector>

namespace lint {

namespace {

std::vector<Violation> check(SourceFile const &file) {
    std::size_t const none = file.tokens.size();
    std::vector<Violation> found;
    for (std::size_t open = 0; open < none; ++open) {
        if ((file.tokens[open].text != "(" && file.tokens[open].text != "{") || file.pair[open] == none) {
            continue;
        }
        std::size_t const close = file.pair[open];
        std::vector<std::size_t> commas;
        std::size_t last_body = none; // of the last lambda with content that another argument follows
        std::size_t body = none;
        for (std::size_t i = open + 1; i < close; ++i) {
            if (file.tokens[i].text == ";") {
                commas.clear(); // a block, and not a list
                break;
            }
            if (file.tokens[i].text == ",") {
                commas.push_back(i);
                last_body = body != none ? body : last_body;
                body = none;
                continue;
            }
            std::size_t const start = lambda_body(file, i);
            if (start != none && file.pair[start] != none) {
                body = file.pair[start] > start + 1 ? start : body;
                i = file.pair[start];
            } else if (file.pair[i] != none) {
                i = file.pair[i];
            }
        }
        if (last_body == none || (!commas.empty() && commas.back() + 1 == close && commas.size() == 1)) {
            continue;
        }
        if (file.tokens[open].text == "(") {
            commas.insert(commas.begin(), open); // clang-format keeps the line breaks of a call only if the first argument has its own line too
        }
        bool is_split = false;
        for (std::size_t const before : commas) {
            if (before + 1 < close && file.tokens[before].line == file.tokens[before + 1].line) {
                Violation one = file.violation(split_arguments.name, file.tokens[before + 1], "A function comes before the last argument, so put each argument on its own line.");
                one.fix.push_back({file.tokens[before + 1].offset, "\n"});
                if (file.tokens[open].text == "{" && !is_split) {
                    // A comma at the end makes clang-format keep one member on each line.
                    is_split = true;
                    one.fix.push_back({file.tokens[open + 1].offset, "\n"});
                    one.fix.push_back({file.tokens[close].offset, commas.back() + 1 == close ? "\n" : ",\n"});
                }
                found.push_back(std::move(one));
            }
        }
    }
    return found;
}

} // namespace

Rule const split_arguments{
    .name = "split-arguments",
    .description = "If a function is not the last argument, each argument has its own line.",
    .check_file = check,
};

} // namespace lint
