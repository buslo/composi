#include "rule.hpp"

#include <span>
#include <vector>

namespace lint {

std::span<Rule const> all_rules() {
    static std::vector<Rule> const rules{
        capture_by_value,
        keyed_loop,
        body_order,
        no_write_in_body,
        no_peek_in_body,
        package_layers,
        theme_colors,
        public_doc,
        const_after_type,
        one_modifier_per_line,
        split_arguments,
        split_parameters,
        split_fields,
        split_lists,
        many_arguments,
        long_line,
    };
    return rules;
}

} // namespace lint
