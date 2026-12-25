#pragma once

#include "source_file.hpp"

#include <span>
#include <string>
#include <vector>

namespace lint {

class Program;

/// One check. A rule that needs no types looks at a SourceFile. The others look at a Program, which is a file with its types.
struct Rule {
    char const *name;
    char const *description; // for `--rules`
    std::vector<Violation> (*check_file)(SourceFile const &file) = nullptr;
    void (*check_program)(Program const &program,
                          std::vector<Violation> &found) = nullptr;
};

/// All rules. Each one is in its own file in `rules`.
std::span<Rule const> all_rules();

extern Rule const body_order;
extern Rule const capture_by_value;
extern Rule const const_after_type;
extern Rule const keyed_loop;
extern Rule const long_line;
extern Rule const many_arguments;
extern Rule const no_peek_in_body;
extern Rule const no_write_in_body;
extern Rule const one_modifier_per_line;
extern Rule const package_layers;
extern Rule const public_doc;
extern Rule const split_arguments;
extern Rule const split_fields;
extern Rule const split_lists;
extern Rule const split_parameters;
extern Rule const theme_colors;

} // namespace lint
