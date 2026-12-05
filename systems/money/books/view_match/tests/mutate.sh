#!/bin/bash
# usage: mutate.sh <worktree>; each mutation must fail a directed test and the fuzz
root=${1:-$PWD}
src=$root/systems/money/books/view_match/src
pkg=//systems/money/books/view_match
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
    gate/tools/buck2 build $pkg:view_match_fuzz__bin --target-platforms toolchains//:linux_fuzz --show-full-output 2>/dev/null | awk '{print $2}' > "${TMPDIR:-.}/fuzzbin"
    (cd "${TMPDIR:-.}" && setarch -R "$(cat fuzzbin)" -seed=1 -runs=200000 -reload=0 >/dev/null 2>&1) && fuzz=survived || fuzz=killed
    unset GIT_DIR
    echo "$1: tests $tests, fuzz $fuzz"
}
while IFS='@' read -r name file from to; do
    mutate "$file" "$from" "$to"
    run "$name"
    git -C "$root" checkout -- systems/money/books/view_match/src
done <<'LIST'
ownership@view_match_on.c@tool > VIEW_MATCH_LAST_TOOL) return view_match_silence();@tool > VIEW_MATCH_LAST_TOOL + 1u) return view_match_silence();
text_bytes@view_match_on.c@    if (answered->text_bytes != tail_bytes) return view_match_broken();@
budget@view_match_suggest.c@VIEW_MATCH_TEXT_BUDGET - VIEW_MATCH_NOT_SHOWN_RESERVE)@VIEW_MATCH_TEXT_BUDGET)
semicolon@view_match_fail.c@    if (failure->kind == PLANNER_FAIL_UNBALANCED || view_match_words_hold_semicolon(failure)) {@    if (failure->kind != PLANNER_FAIL_UNBALANCED && view_match_words_hold_semicolon(failure)) {
void_reason@view_match_on.c@answered->reason >= BOOKS_VOID_DUPLICATE && answered->reason <= BOOKS_VOID_OTHER;@answered->reason <= BOOKS_VOID_OTHER;
reads@view_match_on.c@    return subject->scratch != NULL && reads->book != NULL@    return reads->book != NULL
continuation@view_match_apply.c@    if (answered->item >= answered->count) return;@    if (answered->item > answered->count) return;
note@view_match_notes.c@ is now marked paid by bank (it had no payment link).\n@ is now marked paid by bank.\n
still_open@view_match_apply.c@rows_literal(builder, "Still unmatched in ");@rows_literal(builder, "Still unmatched on ");
LIST
git -C "$root" status --short systems/money/books/view_match/src
