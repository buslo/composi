#include "source_file.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace lint {

namespace {

bool is_word(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_' || static_cast<unsigned char>(c) > 127;
}

/// The end of a string or a character that starts at `start`, also for a raw string.
std::size_t text_end(std::string_view text,
                     std::size_t start,
                     bool raw) {
    if (raw) {
        std::size_t const open = text.find('(', start);
        std::string const close = ")" + std::string(text.substr(start + 1, open - start - 1)) + "\"";
        return std::min(text.size(), text.find(close, open) + close.size());
    }
    std::size_t end = start + 1;
    while (end < text.size() && text[end] != text[start]) {
        end += text[end] == '\\' ? 2 : 1;
    }
    return std::min(text.size(), end + 1);
}

} // namespace

SourceFile::SourceFile(std::string p,
                       std::string t)
    : path(std::move(p)),
      text(std::move(t)) {
    read_tokens();
    find_pairs();
}

bool SourceFile::is_in(std::string_view folder) const {
    return path.starts_with(folder);
}

bool SourceFile::is_header() const {
    return path.ends_with(".hpp");
}

Violation SourceFile::violation(std::string_view rule,
                                Token const &at,
                                std::string message) const {
    return {path, at.line, at.column, std::string(rule), std::move(message)};
}

bool SourceFile::allows(std::string_view rule,
                        int line) const {
    std::string const wanted = "composi-lint: allow(" + std::string(rule) + ") ";
    return std::ranges::any_of(comments, [&](Token const &comment) {
        bool const is_alone = std::ranges::none_of(tokens, [&](Token const &token) {
            return token.line == comment.line;
        });
        return (comment.line == line || (is_alone && comment.line == line - 1)) && comment.text.contains(wanted);
    });
}

void SourceFile::read_tokens() {
    std::string_view const all = text;
    int line = 1;
    std::size_t line_start = 0;
    std::size_t i = 0;
    while (i < all.size()) {
        if (all[i] == '\n') {
            ++line;
            line_start = ++i;
            continue;
        }
        if (std::isspace(static_cast<unsigned char>(all[i])) != 0 || all[i] == '\\') {
            ++i;
            continue;
        }

        std::size_t end = i + 1;
        TokenKind kind = TokenKind::Sign;
        if (all.substr(i).starts_with("//")) {
            kind = TokenKind::Comment;
            end = std::min(all.size(), all.find('\n', i));
        } else if (all.substr(i).starts_with("/*")) {
            kind = TokenKind::Comment;
            end = std::min(all.size(), all.find("*/", i) + 2);
        } else if (all.substr(i).starts_with("#include") || all.substr(i).starts_with("#import")) {
            kind = TokenKind::Include;
            end = std::min(all.size(), all.find('\n', i));
        } else if (all[i] == '"' || all[i] == '\'') {
            kind = TokenKind::Text;
            end = text_end(all, i, false);
        } else if (is_word(all[i])) {
            kind = TokenKind::Word;
            bool const is_number = std::isdigit(static_cast<unsigned char>(all[i])) != 0;
            while (end < all.size() && (is_word(all[end]) || (is_number && (all[end] == '\'' || all[end] == '.')))) {
                ++end;
            }
            if (end < all.size() && all[end] == '"' && all.substr(i, end - i).ends_with('R')) {
                kind = TokenKind::Text;
                end = text_end(all, end, true);
            }
        } else {
            constexpr std::array<std::string_view, 4> pairs{"::", "->", "||", "&&"};
            if (std::ranges::contains(pairs, all.substr(i, 2))) {
                end = i + 2;
            }
        }

        std::string_view const part = all.substr(i, end - i);
        (kind == TokenKind::Comment ? comments : tokens).push_back({kind, part, i, line, static_cast<int>(i - line_start) + 1});
        for (std::size_t at = part.find('\n'); at != std::string_view::npos; at = part.find('\n', at + 1)) {
            ++line;
            line_start = i + at + 1;
        }
        i = end;
    }
}

void SourceFile::find_pairs() {
    pair.assign(tokens.size(), tokens.size());
    std::vector<std::size_t> open;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        if (tokens[i].kind != TokenKind::Sign) {
            continue;
        }
        char const sign = tokens[i].text[0];
        if (sign == '(' || sign == '[' || sign == '{') {
            open.push_back(i);
        } else if ((sign == ')' || sign == ']' || sign == '}') && !open.empty()) {
            pair[i] = open.back();
            pair[open.back()] = i;
            open.pop_back();
        }
    }
}

std::size_t lambda_body(SourceFile const &file,
                        std::size_t start) {
    auto const &tokens = file.tokens;
    std::size_t const none = tokens.size();
    auto const is = [&](std::size_t i, std::string_view text) {
        return i < none && tokens[i].text == text;
    };
    if (!is(start, "[") || file.pair[start] == none) {
        return none;
    }
    if (start > 0) {
        Token const &before = tokens[start - 1];
        bool const is_index = before.text == ")" || before.text == "]" || (before.kind == TokenKind::Word && before.text != "return");
        if (is_index || is(start + 1, "[")) { // an index, or an attribute
            return none;
        }
    }
    std::size_t i = file.pair[start] + 1;
    if (is(i, "(") && file.pair[i] != none) {
        i = file.pair[i] + 1;
    }
    // `mutable`, `-> Type`, or `requires`, which all come before the body.
    while (i < none && !is(i, "{")) {
        if (is(i, ";") || is(i, ",") || is(i, ")") || is(i, "}")) {
            return none;
        }
        i = is(i, "(") && file.pair[i] != none ? file.pair[i] + 1 : i + 1;
    }
    return i;
}

std::string apply_fixes(std::string const &text,
                        std::vector<Violation> const &violations) {
    std::vector<Insertion> all;
    for (Violation const &violation : violations) {
        for (Insertion const &one : violation.fix) {
            if (!std::ranges::contains(all, one)) {
                all.push_back(one);
            }
        }
    }
    std::ranges::stable_sort(all, std::greater{}, &Insertion::offset);
    std::string result = text;
    for (Insertion const &one : all) { // from the end, so the other places stay right
        result.insert(one.offset, one.text);
    }
    return result;
}

} // namespace lint
