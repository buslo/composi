#include "../program.hpp"
#include "../rule.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace lint {

namespace {

/// True for `[&]`, `[&, x]`, and `[&x]`.
bool captures_a_reference(Program const &program,
                          CXCursor lambda) {
    auto const place = program.place(lambda);
    if (!place || place->file->tokens[place->token].text != "[") {
        return false;
    }
    SourceFile const &file = *place->file;
    for (std::size_t i = place->token + 1; i < file.pair[place->token]; ++i) {
        std::string_view const before = file.tokens[i - 1].text;
        if (file.tokens[i].text == "&" && (i == place->token + 1 || before == ",")) {
            return true;
        }
    }
    return false;
}

/// The function that gets the lambda as an argument, or an empty text.
std::string receiver(Ancestors around) {
    for (std::size_t i = around.size(); i-- > 0;) {
        CXCursor const referenced = clang_getCursorReferenced(around[i]);
        CXCursorKind const kind = clang_getCursorKind(around[i]);
        if (kind == CXCursor_CallExpr && clang_getCursorKind(referenced) != CXCursor_Constructor) {
            return text_of(clang_getCursorSpelling(referenced));
        }
        if (kind != CXCursor_UnexposedExpr && kind != CXCursor_CallExpr) {
            break;
        }
    }
    return "";
}

void check(Program const &program,
           std::vector<Violation> &found) {
    program.visit([&](CXCursor cursor, Ancestors ancestors) {
        if (clang_getCursorKind(cursor) != CXCursor_LambdaExpr || !captures_a_reference(program, cursor)) {
            return;
        }
        std::string const name = receiver(ancestors);
        if (name == "run") {
            return; // UndoHistory::run and ui::run call the function before they return
        }
        if (auto const place = program.place(cursor); name == "draw" && place && place->file->is_in("packages/win32/")) {
            return; // Graphics::draw and Surface::draw also do this
        }
        bool const in_modifier = !ancestors.empty() && clang_getCursorKind(ancestors.back()) == CXCursor_InitListExpr;
        bool const is_stored = std::ranges::any_of(conversions(ancestors), [](std::string const &type) {
            return type.contains("std::function<") || type.contains("NodeBuilder");
        });
        if (in_modifier || is_stored || name == "Effect" || name == "post" || name == "update") {
            found.push_back(program.violation(capture_by_value.name, cursor, "This function runs later, so a reference can be dead by then. Capture with [=]."));
        }
    });
}

} // namespace

Rule const capture_by_value{
    .name = "capture-by-value",
    .description = "Content, handlers, and effects run later, so they capture with [=] and not with [&].",
    .check_program = check,
};

} // namespace lint
