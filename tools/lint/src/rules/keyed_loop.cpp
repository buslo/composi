#include "../program.hpp"
#include "../rule.hpp"

#include <string>
#include <vector>

namespace lint {

namespace {

/// True if a loop is nearer than a lambda, Keyed(), or key().
bool in_a_loop_without_key(Ancestors ancestors) {
    for (std::size_t i = ancestors.size(); i-- > 0;) {
        CXCursorKind const kind = clang_getCursorKind(ancestors[i]);
        if (kind == CXCursor_LambdaExpr) {
            return false;
        }
        if (kind == CXCursor_ForStmt || kind == CXCursor_CXXForRangeStmt || kind == CXCursor_WhileStmt) {
            return true;
        }
        std::string const name = kind == CXCursor_CallExpr ? text_of(clang_getCursorSpelling(ancestors[i])) : "";
        if (name == "Keyed" || name == "key") {
            return false;
        }
    }
    return false;
}

bool is_component_call(CXCursor cursor) {
    if (clang_getCursorKind(cursor) != CXCursor_CallExpr || text_of(clang_getCursorSpelling(cursor)) != "operator()") {
        return false;
    }
    std::string const owner = text_of(clang_getCursorSpelling(clang_getCursorSemanticParent(clang_getCursorReferenced(cursor))));
    return owner == "Component";
}

void check(Program const &program,
           std::vector<Violation> &found) {
    program.visit([&](CXCursor cursor, Ancestors ancestors) {
        if (is_component_call(cursor) && in_a_loop_without_key(ancestors)) {
            found.push_back(program.violation(keyed_loop.name, cursor, "All calls in a loop have the same place, so the state follows the order. Use Keyed(id, component, ...)."));
        }
    });
}

} // namespace

Rule const keyed_loop{
    .name = "keyed-loop",
    .description = "A component in a loop needs Keyed(), or its state moves to another row.",
    .check_program = check,
};

} // namespace lint
