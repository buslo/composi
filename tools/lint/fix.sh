#!/bin/sh
# Fixes the line breaks and the format until nothing changes, then shows the other problems.
cd "$(dirname "$0")/../.." || exit 1
lint=./build/debug/tools/lint/composi_lint
sh tools/lint/format.sh -i || exit 1 # first, because an open body makes its line shorter
for round in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16; do
    result=$("$lint" --fix)
    sh tools/lint/format.sh -i || exit 1
    case $result in
        *"Run clang-format now"*) ;;
        *) break ;;
    esac
done
"$lint"
