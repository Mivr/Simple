#!/bin/bash
# usage: [ONLY=<name regexp>] mutate.sh <worktree>; each mutation must fail a directed test and the same repeatable fuzz run
root=${1:-$PWD}
src=$root/systems/money/books/view_status/src
pkg=//systems/money/books/view_status
export PATH=/usr/bin:$PATH
export BUCK2_BIN=${BUCK2_BIN:-/home/mihail/orca-docker/dev-image/buck2}
mutate() {
    local file=$1 from=$2 to=$3
    python3 -I - "$src/$file" "$from" "$to" <<'PY'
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
    gate/tools/buck2 build $pkg:view_status_fuzz__bin --target-platforms toolchains//:linux_fuzz --show-full-output 2>/dev/null | awk '{print $2}' > "${TMPDIR:-.}/fuzzbin"
    (cd "${TMPDIR:-.}" && setarch -R "$(cat fuzzbin)" -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048 >/dev/null 2>&1) && fuzz=survived || fuzz=killed
    unset GIT_DIR
    echo "$1: tests $tests, fuzz $fuzz"
}
while IFS='@' read -r name file from to; do
    [[ -z "$ONLY" || "$name" =~ $ONLY ]] || continue
    mutate "$file" "$from" "$to"
    run "$name"
    git -C "$root" checkout -- systems/money/books/view_status/src
done <<'LIST'
ownership@view_status_on.c@tool == VIEW_STATUS_TOOL_REOPEN;@tool == VIEW_STATUS_TOOL_REOPEN || tool == 18;
text_bytes@view_status_on.c@    if (answered->text_bytes != tail_bytes) return view_status_broken();@
refusal_error@view_status_on.c@outcome == BOOKS_OUTCOME_REFUSED ? 1u : 0u,@outcome == BOOKS_OUTCOME_DONE ? 1u : 0u,
semicolon@view_status_words.c@? ". Nothing changed.\n" : "; nothing changed.\n"@? "; nothing changed.\n" : ". Nothing changed.\n"
not_ready_bit@view_status_words.c@(refusal->not_ready & (1u << index)) == 0u@(refusal->not_ready & (1u << index)) != 0u
before_books@view_status_words.c@refusal->ready_day != 0@refusal->ready_day == 0
steps_open@view_status_month.c@for (uint32_t index = 0; index < VIEW_STATUS_ITEMS_COMPUTED; index++) {@for (uint32_t index = 0; index < VIEW_STATUS_ITEMS; index++) {
closing_hint@view_status_month.c@subject->today < list->close_from_day@subject->today > list->close_from_day
figures_changed@view_status_month.c@differs[2] = now.receipts_cents != row->figures.receipts_cents;@differs[2] = now.receipts_cents == row->figures.receipts_cents;
unknown_module@view_status_item.c@{"bankbook", "fiscal",  "invoices",@{"fiscal", "bankbook",  "invoices",
confirmed_by@view_status_item.c@mark->action != BOOKS_MARK_CONFIRM) return;@mark->action == BOOKS_MARK_CONFIRM) return;
waiver_subject@view_status_item.c@if (mark->subject == 0u) return;@if (mark->subject == 1u) return;
gap_dispatch@view_status_gap.c@code <= MONTHCHECK_CODE_PRINTED_DIFFERS@code < MONTHCHECK_CODE_PRINTED_DIFFERS
noun@view_status_put.c@count == 1u ? noun->one : noun->many@count == 2u ? noun->one : noun->many
clamp@view_status_put.c@return day > VIEW_STATUS_LAST_DAY ? VIEW_STATUS_LAST_DAY : (int32_t)day;@return (int32_t)day;
LIST
git -C "$root" status --short systems/money/books/view_status/src
