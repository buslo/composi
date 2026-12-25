#!/bin/sh
# Runs clang-format on all code: `format.sh -i` changes the files, and `format.sh --dry-run -Werror` only checks them.
cd "$(dirname "$0")/../.." || exit 1
clang_format=$(xcrun -f clang-format 2>/dev/null || echo clang-format)
git ls-files -z --cached --others --exclude-standard -- 'packages/*.[ch]pp' 'packages/*.mm' 'examples/*.[ch]pp' 'examples/*.mm' 'benchmarks/*.[ch]pp' 'benchmarks/*.mm' 'tools/lint/src/*.[ch]pp' 'tools/lint/test/*.[ch]pp' |
    xargs -0 -P 8 -n 20 "$clang_format" "$@"
