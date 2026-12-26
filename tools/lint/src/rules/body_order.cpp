#include "../program.hpp"
#include "../rule.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace lint {

namespace {

/// The parts of a component body, in their order.
enum class Part {
    Environment, // a value of a Local
    State,
    Derived,
    Request, // a query or a mutation
    Local,
    Effect,
    Tree,
};

constexpr std::array<char const *, 7> kNames{
    "the environment",
    "State",
    "Derived",
    "queries and mutations",
    "local variables",
    "effects",
    "the tree",
};

struct Statement {
    CXCursor cursor;
    Part part;
    std::vector<CXCursor> variables; // that it declares
    bool leaves = false;             // has a `return`, so the statements after it cannot move before it
};

std::vector<CXCursor> children_of(CXCursor cursor) {
    std::vector<CXCursor> all;
    clang_visitChildren(
       cursor,
       [](CXCursor child, CXCursor, CXClientData data) {
           static_cast<std::vector<CXCursor> *>(data)->push_back(child);
           return CXChildVisit_Continue;
       },
       &all);
    return all;
}

/// Calls `body` for the cursor and for each one in it. Without `with_lambdas`, it skips the body of each lambda.
template <class F>
void each(CXCursor cursor,
          bool with_lambdas,
          F const &body) {
    body(cursor);
    if (!with_lambdas && clang_getCursorKind(cursor) == CXCursor_LambdaExpr) {
        return;
    }
    for (CXCursor const child : children_of(cursor)) {
        each(child, with_lambdas, body);
    }
}

std::string owner_of(CXCursor call) {
    return text_of(clang_getCursorSpelling(clang_getCursorSemanticParent(clang_getCursorReferenced(call))));
}

Part part_of_variable(CXCursor variable) {
    std::string type = type_of(variable);
    if (type.starts_with("const ")) {
        type = type.substr(6);
    }
    type = type.substr(0, type.find('<'));
    auto const is = [&](std::string const &name) {
        return type == "composi::" + name || type == "composi::ui::" + name;
    };
    if (is("Query") || is("PagedQuery") || is("Mutation") || is("Preload")) {
        return Part::Request;
    }
    if (is("Derived")) {
        return Part::Derived;
    }
    if (is("Chain")) {
        return Part::Tree;
    }
    if (type.ends_with("Configuration")) {
        return Part::Local; // it can read the environment for one of its members
    }
    Part part = is("State") || is("Draft") || is("NavigationPath") || is("UndoHistory") || is("Toasts") || is("SettingsStore") ? Part::State : Part::Local;
    each(variable, false, [&](CXCursor cursor) {
        if (clang_getCursorKind(cursor) != CXCursor_CallExpr) {
            return;
        }
        std::string const name = text_of(clang_getCursorSpelling(cursor));
        if (name == "current" && owner_of(cursor) == "Local") {
            part = Part::Environment;
        } else if (name == "remember" && part == Part::Local) {
            part = Part::State;
        }
    });
    return part;
}

/// An effect, a part of the tree, or a statement that only computes a local variable, such as a loop that fills a vector.
Part part_of_statement(CXCursor statement) {
    Part part = Part::Local;
    each(statement, false, [&](CXCursor cursor) {
        if (clang_getCursorKind(cursor) != CXCursor_CallExpr) {
            return;
        }
        std::string const name = text_of(clang_getCursorSpelling(cursor));
        bool const draws = type_of(cursor) == "composi::Chain" || owner_of(cursor) == "Component" || name == "match" || name == "Keyed" || name == "emit" || name.starts_with("Provide");
        if (draws) {
            part = Part::Tree;
        } else if (name == "Effect" && part == Part::Local) {
            part = Part::Effect;
        }
    });
    return part;
}

std::vector<Statement> statements_of(CXCursor body) {
    std::vector<Statement> all;
    for (CXCursor const cursor : children_of(body)) {
        Statement one{.cursor = cursor, .part = Part::Local, .variables = {}};
        if (clang_getCursorKind(cursor) == CXCursor_DeclStmt) {
            for (CXCursor const variable : children_of(cursor)) {
                if (clang_getCursorKind(variable) == CXCursor_VarDecl) {
                    one.part = one.variables.empty() ? part_of_variable(variable) : one.part;
                    one.variables.push_back(variable);
                }
            }
            if (one.variables.empty()) {
                continue; // a type or a `using`
            }
        } else {
            one.part = part_of_statement(cursor);
        }
        each(cursor, false, [&](CXCursor inside) {
            one.leaves = one.leaves || clang_getCursorKind(inside) == CXCursor_ReturnStmt;
        });
        // A variable cannot come before the ones that it uses, so it belongs to the last part of them.
        each(cursor, true, [&](CXCursor inside) {
            CXCursor const used = clang_getCursorReferenced(inside);
            for (Statement const &before : all) {
                bool const uses = std::ranges::any_of(before.variables, [&](CXCursor variable) {
                    return clang_equalCursors(variable, used) != 0;
                });
                if (uses) {
                    one.part = std::max(one.part, before.part);
                }
            }
        });
        all.push_back(std::move(one));
    }
    return all;
}

/// True for the function of a Component, and for the one of `component([=] { ... })`.
bool is_component(Ancestors around) {
    bool const converts = std::ranges::any_of(conversions(around), [](std::string const &type) {
        return type.contains("composi::Component<");
    });
    for (std::size_t i = around.size(); !converts && i-- > 0;) {
        CXCursorKind const kind = clang_getCursorKind(around[i]);
        bool const is_call = kind == CXCursor_CallExpr && clang_getCursorKind(clang_getCursorReferenced(around[i])) != CXCursor_Constructor;
        if (is_call) {
            return text_of(clang_getCursorSpelling(around[i])).starts_with("component");
        }
        if (kind != CXCursor_CallExpr && kind != CXCursor_UnexposedExpr) {
            break;
        }
    }
    return converts;
}

void check(Program const &program,
           std::vector<Violation> &found) {
    program.visit([&](CXCursor cursor,
                      Ancestors ancestors) {
        bool const is_body = clang_getCursorKind(cursor) == CXCursor_CompoundStmt && !ancestors.empty() && clang_getCursorKind(ancestors.back()) == CXCursor_LambdaExpr;
        if (!is_body || !is_component(ancestors.first(ancestors.size() - 1))) {
            return;
        }
        std::vector<Statement> const all = statements_of(cursor);
        std::size_t start = 0;
        for (std::size_t i = 0; i < all.size(); ++i) {
            if (all[i].leaves) {
                start = i + 1; // `if (!note) { return; }` can be at any place
                continue;
            }
            for (std::size_t before = start; before < i; ++before) {
                if (all[before].part > all[i].part) {
                    std::string const message = std::string("Put ") + kNames[static_cast<std::size_t>(all[i].part)] + " before " + kNames[static_cast<std::size_t>(all[before].part)] + ".";
                    found.push_back(program.violation(body_order.name, all[i].cursor, message));
                    break;
                }
            }
        }
    });
}

} // namespace

Rule const body_order{
    .name = "body-order",
    .description = "A component body has the environment first, then State, Derived, queries and mutations, local variables, effects, and the tree.",
    .check_program = check,
};

} // namespace lint
