#!/bin/bash
# usage: mutate.sh <worktree>; each mutation must fail a directed test and the fuzz
root=${1:-$PWD}
src=$root/systems/money/books/view_lines/src
pkg=//systems/money/books/view_lines
mutate() {
    local file=$1 from=$2 to=$3
    python3 - "$src/$file" "$from" "$to" <<'PY'
import sys
path, old, new = sys.argv[1:4]
text = open(path).read()
assert text.count(old) == 1, old
open(path, "w").write(text.replace(old, new))
PY
}
run() {
    cd "$root"
    export GIT_DIR=/nonexistent-for-buck2-identity
    local tests fuzz
    gate/tools/buck2 test $pkg/... --target-platforms toolchains//:linux_release >/dev/null 2>&1 && tests=survived || tests=killed
    gate/tools/buck2 build $pkg:view_lines_fuzz__bin --target-platforms toolchains//:linux_fuzz --show-full-output 2>/dev/null | awk '{print $2}' > "${TMPDIR:-.}/fuzzbin"
    (cd "${TMPDIR:-.}" && setarch -R "$(cat fuzzbin)" -seed=1 -runs=200000 -reload=0 >/dev/null 2>&1) && fuzz=survived || fuzz=killed
    unset GIT_DIR
    echo "$1: tests $tests, fuzz $fuzz"
}
while IFS='@' read -r name file from to; do
    mutate "$file" "$from" "$to"
    run "$name"
    git -C "$root" checkout -- systems/money/books/view_lines/src
done <<'LIST'
ownership@view_lines_on.c@return tool < VIEW_LINES_TOOLS || tool >= BOOKS_TOOLS;@return tool < VIEW_LINES_TOOLS + 1u || tool >= BOOKS_TOOLS;
text_bytes@view_lines_on.c@    if (answered->text_bytes != tail_bytes) return view_lines_broken();@
budget@view_lines_list.c@VIEW_LINES_TEXT_BUDGET - VIEW_LINES_NOT_SHOWN_RESERVE)@VIEW_LINES_TEXT_BUDGET)
semicolon@view_lines_words.c@? ". Nothing changed.\n" : "; nothing changed.\n"@? "; nothing changed.\n" : ". Nothing changed.\n"
voided@view_lines_item.c@    return entry != NULL && (entry->flags & LEDGER_SHARED_FLAG_VOIDED) != 0u;@    return entry != NULL && (entry->flags & LEDGER_SHARED_FLAG_VOIDED) == 0u;
sum@view_lines_put.c@if (second > 0 && first > INT64_MAX - second) return INT64_MAX;@
LIST
git -C "$root" status --short systems/money/books/view_lines/src
