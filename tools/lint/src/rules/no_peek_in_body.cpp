#include "../program.hpp"
#include "../rule.hpp"

#include <string>
#include <vector>

namespace lint {

namespace {

void check(Program const &program,
           std::vector<Violation> &found) {
    program.visit([&](CXCursor cursor, Ancestors ancestors) {
        if (clang_getCursorKind(cursor) != CXCursor_CallExpr || text_of(clang_getCursorSpelling(cursor)) != "peek") {
            return;
        }
        auto const lambda = nearest_lambda(ancestors);
        if (lambda && draws(ancestors.first(*lambda))) {
            found.push_back(program.violation(no_peek_in_body.name, cursor, "peek() does not subscribe, so the element does not change with the State. Read it with *."));
        }
    });
}

} // namespace

Rule const no_peek_in_body{
    .name = "no-peek-in-body",
    .description = "A component body reads a State with *, and not with peek().",
    .check_program = check,
};

} // namespace lint
