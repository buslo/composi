#include "groups.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>
#include <utility>
#include <vector>

namespace lint {

namespace {

/// The `>` of the template arguments whose `<` is at `start`, or `start` if this is a comparison.
std::size_t end_of_template(SourceFile const &file,
                            std::size_t start) {
    std::size_t depth = 0;
    for (std::size_t i = start; i < file.tokens.size(); ++i) {
        Token const &token = file.tokens[i];
        if (token.text == "<") {
            ++depth;
        } else if (token.text == ">") {
            if (--depth == 0) {
                return i;
            }
        } else if (token.text == "(" && file.pair[i] < file.tokens.size()) {
            i = file.pair[i]; // a function type
        } else if (token.kind != TokenKind::Word && token.text != "::" && token.text != "," && token.text != "*" && token.text != "&" && token.text != ".") {
            return start;
        }
    }
    return start;
}

/// True if the item that ends before `end` is a type and a name, such as `Size const &size` or `int a = 1`.
bool is_parameter(SourceFile const &file, std::size_t start, std::size_t end) {
    std::size_t name = start;
    while (name + 1 < end && file.tokens[name + 1].text != "=") {
        std::size_t const other = file.pair[name];
        name = other < end && other > name ? other : name + 1;
    }
    if (name == start || file.tokens[name].kind != TokenKind::Word) {
        return false;
    }
    std::size_t type = name - 1;
    while (type > start && (file.tokens[type].text == "*" || file.tokens[type].text == "&" || file.tokens[type].text == "&&")) {
        --type;
    }
    Token const &sign = file.tokens[name - 1];
    bool const touches = sign.offset + sign.text.size() == file.tokens[name].offset; // `Size &size`, and not `a & b`
    return (type == name - 1 || touches) && ((file.tokens[type].kind == TokenKind::Word && file.tokens[type].text != "sizeof") || file.tokens[type].text == ">");
}

/// True for `Point{`, `= {`, `return {`, and a list in a list. False for the body of a function or a namespace.
bool starts_list(SourceFile const &file, std::size_t open) {
    constexpr std::array<std::string_view, 5> befores{"=", "return", "{", ",", "("};
    if (open == 0) {
        return false;
    }
    Token const &before = file.tokens[open - 1];
    return std::ranges::contains(befores, before.text) || before.offset + before.text.size() == file.tokens[open].offset;
}

/// True if the token at `i` is a part of an operator with two sides, such as `a && b`. A modifier is not one.
bool is_operator(SourceFile const &file, std::size_t i) {
    std::string_view const text = file.tokens[i].text;
    if (text == "&&" || text == "||" || text == "?" || text == "+" || text == "-" || text == "/" || text == "*") {
        Token const &token = file.tokens[i];
        bool const has_space = i + 1 < file.tokens.size() && file.tokens[i + 1].offset != token.offset + text.size();
        return has_space; // and not `*state`, `Object &&object`, or `->`
    }
    bool const has_space_before = i > 0 && file.tokens[i - 1].offset + file.tokens[i - 1].text.size() != file.tokens[i].offset;
    bool const compares = (text == "<" || text == ">") && has_space_before; // and not `State<int>`
    return compares || ((text == "=" || text == "!") && file.tokens[i + 1].text == "=");
}

} // namespace

std::vector<Group> find_groups(SourceFile const &file, std::size_t min_items) {
    std::size_t const none = file.tokens.size();
    std::vector<Group> all;
    for (std::size_t open = 0; open < none; ++open) {
        std::string_view const text = file.tokens[open].text;
        if ((text != "(" && text != "{") || file.pair[open] == none) {
            continue;
        }
        Group group{open, file.pair[open], {}};
        bool const is_type = text == "(" && group.close + 1 < none && file.tokens[group.close + 1].text == ">";
        bool is_block = text == "{" && !starts_list(file, open);
        for (std::size_t i = open + 1; i < group.close; ++i) {
            std::string_view const inside = file.tokens[i].text;
            if (inside == ";") {
                is_block = true;
                break;
            }
            if (inside == ",") {
                if (i + 1 == group.close) {
                    group.has_last_comma = true;
                } else {
                    group.commas.push_back(i);
                }
            } else if (inside == "<") {
                i = end_of_template(file, i);
            } else if (file.pair[i] != none) {
                i = file.pair[i];
            }
        }
        if (!is_block && !is_type && group.close > open + 1 && group.commas.size() + 1 >= min_items) {
            all.push_back(std::move(group));
        }
    }
    return all;
}

bool has_parameters(SourceFile const &file, Group const &group) {
    constexpr std::array<std::string_view, 9> no_names{"if", "for", "while", "switch", "catch", "return", "requires", "sizeof", "decltype"};
    constexpr std::array<std::string_view, 4> after{"const", "override", "noexcept", "final"};
    if (file.tokens[group.open].text != "(" || group.open < 1 || group.close + 1 >= file.tokens.size()) {
        return false;
    }
    Token const &name = file.tokens[group.open - 1];
    if (name.text == "]") { // `Component const row([](Mail mail, State<bool> on) {`
        std::size_t const start = file.pair[group.open - 1];
        return start > 3 && start < file.tokens.size() && file.tokens[start - 1].text == "(" && file.tokens[start - 3].text == "const" && file.tokens[start - 4].text == "Component";
    }
    if (name.kind == TokenKind::Word && std::ranges::contains(no_names, name.text)) {
        return false;
    }
    bool const is_operator = group.open > 2 && (file.tokens[group.open - 2].text == "operator" || file.tokens[group.open - 3].text == "operator");
    if (name.kind != TokenKind::Word && !is_operator) {
        return false;
    }
    if (std::ranges::contains(after, file.tokens[group.close + 1].text)) {
        return true;
    }
    std::size_t start = group.open + 1;
    for (std::size_t const comma : group.commas) {
        if (is_parameter(file, start, comma)) {
            return true;
        }
        start = comma + 1;
    }
    return is_parameter(file, start, group.close);
}

bool is_operand(SourceFile const &file, std::size_t open) {
    std::size_t const none = file.tokens.size();
    auto const ends = [](std::string_view text) {
        return text == "," || text == ";" || text == "}" || text == ")" || text == "]" || text == "|";
    };
    for (std::size_t i = file.pair[open] + 1; i < none && !ends(file.tokens[i].text); ++i) {
        if (is_operator(file, i)) {
            return true;
        }
        if (file.pair[i] != none) {
            i = file.pair[i];
        }
    }
    bool is_same_item = true;
    for (std::size_t i = open; i-- > 0;) {
        std::string_view const text = file.tokens[i].text;
        if (text == ";" || (text == "}" && file.tokens[i + 1].line != file.tokens[i].line)) {
            return false; // the statement before this one
        }
        if (file.pair[i] != none && file.pair[i] < i) {
            i = file.pair[i];
        } else if (text == "(" || text == "[") {
            return is_operand(file, i);
        } else if (text == "{") {
            Token const &before = file.tokens[i - 1];
            bool const is_list = before.offset + before.text.size() == file.tokens[i].offset; // `Point{`, and not `if (a) {`
            return is_list && is_operand(file, i);
        } else if (text == "," || text == "|") {
            is_same_item = false;
        } else if (is_same_item && is_operator(file, i)) {
            return true;
        }
    }
    return false;
}

bool is_split(SourceFile const &file, Group const &group) {
    return has_line_break(file, group.open) && has_line_break(file, group.close - 1) && std::ranges::all_of(group.commas, [&](std::size_t comma) {
               return has_line_break(file, comma);
           });
}

bool has_line_break(SourceFile const &file, std::size_t before) {
    return file.tokens[before].line != file.tokens[before + 1].line;
}

void split(SourceFile const &file, Group const &group, Violation &violation) {
    bool const is_lambda = group.open > 0 && file.tokens[group.open - 1].text == "]"; // its first parameter stays after the `(`
    if (!is_lambda && !has_line_break(file, group.open)) {
        violation.fix.push_back({file.tokens[group.open + 1].offset, "\n"});
    }
    for (std::size_t const comma : group.commas) {
        if (!has_line_break(file, comma)) {
            violation.fix.push_back({file.tokens[comma + 1].offset, "\n"});
        }
    }
    if (file.tokens[group.open].text == "{" && !group.has_last_comma) {
        violation.fix.push_back({file.tokens[group.close].offset, ",\n"}); // makes clang-format keep one item on each line
    }
}

} // namespace lint
