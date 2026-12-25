#pragma once

#include "source_file.hpp"

#include <cstddef>
#include <vector>

namespace lint {

/// The arguments of a call, or the items of a list.
struct Group {
    std::size_t open;
    std::size_t close;
    std::vector<std::size_t> commas; // without the comma after the last item
    bool has_last_comma = false;
};

/// All groups with `min_items` or more items. An outer group comes before the groups in it.
std::vector<Group> find_groups(SourceFile const &file, std::size_t min_items = 2);

/// True if the group is a part of an expression with operators, where clang-format removes the line breaks.
bool is_operand(SourceFile const &file, std::size_t open);

/// True if the group holds the parameters of a function or of a component, and not the arguments of a call.
bool has_parameters(SourceFile const &file, Group const &group);

/// True if the token after `before` is on another line.
bool has_line_break(SourceFile const &file, std::size_t before);

/// True if each item is on its own line, and the brackets too.
bool is_split(SourceFile const &file, Group const &group);

/// Adds the line breaks that put each item of the group on its own line.
void split(SourceFile const &file, Group const &group, Violation &violation);

} // namespace lint
