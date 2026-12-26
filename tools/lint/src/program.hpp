#pragma once

#include "source_file.hpp"

#include <clang-c/Index.h>

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace lint {

/// Returns the text of a CXString, and frees it.
std::string text_of(CXString text);

/// A path with `/`, because Windows also permits `\`.
std::string with_slashes(std::string path);

/// The type of a cursor without its aliases, such as `const composi::State<int>`.
std::string type_of(CXCursor cursor);

/// The cursors around another one. The nearest one is last.
using Ancestors = std::span<CXCursor const>;

/// The place of the nearest lambda in `ancestors`, or nothing.
std::optional<std::size_t> nearest_lambda(Ancestors ancestors);

/// The types that a lambda converts to, such as std::function or NodeBuilder. `around` holds the cursors around the lambda.
std::vector<std::string> conversions(Ancestors around);

/// True if the lambda draws: it is the function of a Component, or the content of a container.
bool draws(Ancestors around);

/// A C++ file with its types, and with the headers of the repository that no other Program has.
class Program {
public:
    /// Takes a header for one Program. Returns false if another one has it.
    using Claim = std::function<bool(std::string const &path)>;

    /// `root` is the folder of the repository. `text` replaces the content of the file on the disk, for a test.
    /// Throws std::runtime_error if the file does not compile.
    Program(std::string const &root,
            std::string const &path,
            std::vector<std::string> const &arguments,
            Claim const &claim,
            std::optional<std::string> const &text = {});
    ~Program();
    Program(Program const &) = delete;
    Program &operator=(Program const &) = delete;

    /// Calls `body` for each cursor in the files of the Program.
    void visit(std::function<void(CXCursor cursor,
                                  Ancestors ancestors)> const &body) const;

    /// The file of the cursor, and the index of its first token.
    struct Place {
        SourceFile const *file;
        std::size_t token;
    };
    std::optional<Place> place(CXCursor cursor) const;

    Violation violation(std::string_view rule,
                        CXCursor at,
                        std::string message) const;
    std::vector<std::unique_ptr<SourceFile>> const &files() const {
        return files_;
    }

private:
    SourceFile const *file_of(CXCursor cursor,
                              unsigned *offset) const;

    CXIndex index_ = nullptr;
    CXTranslationUnit unit_ = nullptr;
    std::vector<std::unique_ptr<SourceFile>> files_;
    std::map<CXFile, SourceFile const *> by_file_;
    std::vector<CXCursor> roots_; // the declarations at the top of these files
};

} // namespace lint
