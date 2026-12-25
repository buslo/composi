#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace lint {

enum class TokenKind {
    Word, // an identifier, a keyword, or a number
    Text, // a string or a character, with its quotes
    Comment,
    Include, // a whole #include line
    Sign,    // one sign, or one of `::`, `->`, `||`, and `&&`
};

struct Token {
    TokenKind kind;
    std::string_view text;
    std::size_t offset;
    int line;
    int column;
};

/// Puts `text` at `offset`, for `--fix`.
struct Insertion {
    std::size_t offset;
    std::string text;
    bool operator==(Insertion const &) const = default;
};

struct Violation {
    std::string path;
    int line;
    int column;
    std::string rule;
    std::string message;
    std::vector<Insertion> fix = {};
};

/// One file, without the knowledge of its types. The views point into `text`, so it cannot move.
class SourceFile {
public:
    /// `path` is relative to the repository.
    SourceFile(std::string path,
               std::string text);
    SourceFile(SourceFile const &) = delete;
    SourceFile &operator=(SourceFile const &) = delete;

    /// True if `path` starts with `folder`.
    bool is_in(std::string_view folder) const;
    bool is_header() const;

    Violation violation(std::string_view rule,
                        Token const &at,
                        std::string message) const;

    /// True if a comment on the line, or alone on the line before it, permits the rule: `// composi-lint: allow(theme-colors) the color of a person`.
    /// The reason is necessary.
    bool allows(std::string_view rule,
                int line) const;

    std::string const path;
    std::string const text;
    std::vector<Token> tokens; // without the comments
    std::vector<Token> comments;

    /// The index of the other bracket, or the number of tokens for a token that is not a bracket.
    std::vector<std::size_t> pair;

private:
    void read_tokens();
    void find_pairs();
};

/// The first token of the body of a lambda whose `[` is at `start`, or the number of tokens if this is no lambda.
std::size_t lambda_body(SourceFile const &file,
                        std::size_t start);

/// The text with all insertions.
std::string apply_fixes(std::string const &text,
                        std::vector<Violation> const &violations);

} // namespace lint
