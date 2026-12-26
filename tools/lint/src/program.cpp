#include "program.hpp"

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace lint {

std::string text_of(CXString text) {
    char const *const content = clang_getCString(text);
    std::string result = content != nullptr ? content : "";
    clang_disposeString(text);
    return result;
}

std::string with_slashes(std::string path) {
#ifdef _WIN32
    std::ranges::replace(path, '\\', '/');
#endif
    return path;
}

std::string type_of(CXCursor cursor) {
    return text_of(clang_getTypeSpelling(clang_getCanonicalType(clang_getCursorType(cursor))));
}

std::optional<std::size_t> nearest_lambda(Ancestors ancestors) {
    for (std::size_t i = ancestors.size(); i-- > 0;) {
        if (clang_getCursorKind(ancestors[i]) == CXCursor_LambdaExpr) {
            return i;
        }
    }
    return std::nullopt;
}

std::vector<std::string> conversions(Ancestors around) {
    std::vector<std::string> types;
    for (CXCursor const &cursor : around | std::views::reverse) {
        CXCursorKind const kind = clang_getCursorKind(cursor);
        bool const is_constructor = kind == CXCursor_CallExpr && clang_getCursorKind(clang_getCursorReferenced(cursor)) == CXCursor_Constructor;
        if (kind != CXCursor_UnexposedExpr && !is_constructor) {
            break;
        }
        types.push_back(type_of(cursor));
    }
    return types;
}

bool draws(Ancestors around) {
    return std::ranges::any_of(conversions(around), [](std::string const &type) {
        return type.contains("composi::NodeBuilder") || type.contains("composi::Component<");
    });
}

Program::Program(std::string const &root,
                 std::string const &path,
                 std::vector<std::string> const &arguments,
                 Claim const &claim,
                 std::optional<std::string> const &text) {
    index_ = clang_createIndex(0, 0);
    std::vector<char const *> pointers;
#ifdef COMPOSI_CLANG_RESOURCES
    pointers.insert(pointers.end(), {"-resource-dir", COMPOSI_CLANG_RESOURCES}); // libclang searches them next to itself
#endif
    for (std::string const &argument : arguments) {
        pointers.push_back(argument.c_str());
    }
    std::string const full = root + "/" + path;
    CXUnsavedFile unsaved{full.c_str(), text ? text->c_str() : nullptr, text ? static_cast<unsigned long>(text->size()) : 0};
    CXErrorCode const code = clang_parseTranslationUnit2(index_, full.c_str(), pointers.data(), static_cast<int>(pointers.size()), &unsaved, text ? 1 : 0, CXTranslationUnit_None, &unit_);
    std::string problem = code == CXError_Success ? "" : "libclang cannot read the file";
    for (unsigned i = 0; code == CXError_Success && problem.empty() && i < clang_getNumDiagnostics(unit_); ++i) {
        CXDiagnostic const diagnostic = clang_getDiagnostic(unit_, i);
        if (clang_getDiagnosticSeverity(diagnostic) >= CXDiagnostic_Error) {
            problem = text_of(clang_formatDiagnostic(diagnostic, clang_defaultDiagnosticDisplayOptions()));
        }
        clang_disposeDiagnostic(diagnostic);
    }
    if (!problem.empty()) {
        clang_disposeTranslationUnit(unit_);
        clang_disposeIndex(index_);
        throw std::runtime_error(problem);
    }

    struct Search {
        Program &program;
        std::string const &root;
        std::string const &path;
        Claim const &claim;
        std::optional<std::string> const &text;
    } search{*this, root, path, claim, text};
    auto const look = [](CXCursor cursor, CXCursor, CXClientData data) {
        auto &[program, folder, main, take, content] = *static_cast<Search *>(data);
        CXFile file = nullptr;
        clang_getExpansionLocation(clang_getCursorLocation(cursor), &file, nullptr, nullptr, nullptr);
        if (file == nullptr) {
            return CXChildVisit_Continue;
        }
        if (!program.by_file_.contains(file)) {
            std::string const name = with_slashes(text_of(clang_getFileName(file)));
            SourceFile const *known = nullptr;
            std::string const relative = name.starts_with(folder + "/") ? name.substr(folder.size() + 1) : "";
            bool const is_ours = relative.starts_with("packages/") || relative.starts_with("examples/") || relative == main;
            if (is_ours && (relative == main || take(relative))) {
                std::ifstream stream(name, std::ios::binary);
                std::string on_disk{std::istreambuf_iterator<char>(stream), {}};
                program.files_.push_back(std::make_unique<SourceFile>(relative, relative == main && content ? *content : std::move(on_disk)));
                known = program.files_.back().get();
            }
            program.by_file_[file] = known;
        }
        if (program.by_file_[file] != nullptr) {
            program.roots_.push_back(cursor);
        }
        return CXChildVisit_Continue;
    };
    clang_visitChildren(clang_getTranslationUnitCursor(unit_), look, &search);
}

Program::~Program() {
    clang_disposeTranslationUnit(unit_);
    clang_disposeIndex(index_);
}

void Program::visit(std::function<void(CXCursor cursor,
                                       Ancestors ancestors)> const &body) const {
    struct Walk {
        std::function<void(CXCursor cursor, Ancestors ancestors)> const &body;
        std::vector<CXCursor> ancestors;

        void enter(CXCursor cursor) {
            body(cursor, ancestors);
            ancestors.push_back(cursor);
            clang_visitChildren(
               cursor,
               [](CXCursor child, CXCursor, CXClientData data) {
                   static_cast<Walk *>(data)->enter(child);
                   return CXChildVisit_Continue;
               },
               this);
            ancestors.pop_back();
        }
    } walk{body, {}};
    for (CXCursor const root : roots_) {
        walk.enter(root);
    }
}

SourceFile const *Program::file_of(CXCursor cursor,
                                   unsigned *offset) const {
    CXFile file = nullptr;
    clang_getExpansionLocation(clang_getCursorLocation(cursor), &file, nullptr, nullptr, offset);
    auto const found = by_file_.find(file);
    return found != by_file_.end() ? found->second : nullptr;
}

std::optional<Program::Place> Program::place(CXCursor cursor) const {
    unsigned offset = 0;
    SourceFile const *const file = file_of(cursor, &offset);
    if (file == nullptr) {
        return std::nullopt;
    }
    auto const token = std::ranges::lower_bound(file->tokens, std::size_t{offset}, {}, &Token::offset);
    if (token == file->tokens.end()) {
        return std::nullopt;
    }
    return Place{file, static_cast<std::size_t>(token - file->tokens.begin())};
}

Violation Program::violation(std::string_view rule,
                             CXCursor at,
                             std::string message) const {
    if (auto const found = place(at)) {
        return found->file->violation(rule, found->file->tokens[found->token], std::move(message));
    }
    return {files_.empty() ? "" : files_.front()->path, 1, 1, std::string(rule), std::move(message)};
}

} // namespace lint
