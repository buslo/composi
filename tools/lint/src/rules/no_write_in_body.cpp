#include "../program.hpp"
#include "../rule.hpp"

#include <string>
#include <vector>

namespace lint {

namespace {

void check(Program const &program,
           std::vector<Violation> &found) {
    program.visit([&](CXCursor cursor, Ancestors ancestors) {
        if (clang_getCursorKind(cursor) != CXCursor_CallExpr) {
            return;
        }
        std::string const name = text_of(clang_getCursorSpelling(cursor));
        if (name != "operator=" && name != "operator()") {
            return;
        }
        auto const lambda = nearest_lambda(ancestors);
        if (!lambda || !draws(ancestors.first(*lambda))) {
            return;
        }
        std::string const owner = text_of(clang_getCursorSpelling(clang_getCursorSemanticParent(clang_getCursorReferenced(cursor))));
        if (name == "operator=" && owner == "State") {
            found.push_back(program.violation(no_write_in_body.name, cursor, "The body writes a State each time that it runs. Write it in a handler or in an Effect()."));
        } else if (name == "operator()" && owner == "Mutation") {
            found.push_back(program.violation(no_write_in_body.name, cursor, "The body sends a request each time that it runs. Call the Mutation in a handler."));
        }
    });
}

} // namespace

Rule const no_write_in_body{
    .name = "no-write-in-body",
    .description = "A component body writes no State and calls no Mutation.",
    .check_program = check,
};

} // namespace lint
