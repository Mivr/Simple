#!/bin/bash
# usage: [ONLY=<regex of names>] mutate.sh <worktree>; each mutation must fail a directed test and the fuzz
root=${1:-$PWD}
src=$root/systems/money/invoices/view_list/src
pkg=//systems/money/invoices/view_list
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
    gate/tools/buck2 build $pkg:view_list_fuzz__bin --target-platforms toolchains//:linux_fuzz --show-full-output 2>/dev/null | awk '{print $2}' > "${TMPDIR:-.}/fuzzbin"
    (cd "${TMPDIR:-.}" && setarch -R "$(cat fuzzbin)" -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048 >/dev/null 2>&1) && fuzz=survived || fuzz=killed
    unset GIT_DIR
    echo "$1: tests $tests, fuzz $fuzz"
}
while IFS='@' read -r name file from to; do
    [[ -z ${ONLY:-} || $name =~ $ONLY ]] || continue
    mutate "$file" "$from" "$to"
    run "$name"
    git -C "$root" checkout -- systems/money/invoices/view_list/src
done <<'LIST'
list_text_bytes@view_list_holds.c@    if (answered->text_bytes != 0u) return false;@
supplier_bytes@view_list_on.c@answered->text_bytes != subject->text.len || answered->supplier_bytes != 0u@answered->text_bytes != subject->text.len
tail_length@view_list_on.c@!= tail_bytes) return view_list_broken();@> tail_bytes) return view_list_broken();
dates_in_order@view_list_holds.c@answered->to_day < answered->from_day@answered->to_day <= answered->from_day
given_fields@view_list_holds.c@    if (tool == VIEW_LIST_TOOL_CORRECT && answered->given == 0u) return false;@
to_day_inclusive@view_list_filter.c@day > filter->to_day@day >= filter->to_day
digits_only@view_list_filter.c@> '9'@> '8'
case_fold@view_list_filter.c@letter <= 'Z'@letter <= 'Y'
page_budget@view_list_list.c@(int64_t)VIEW_LIST_TEXT_BUDGET - VIEW_LIST_NOT_SHOWN_RESERVE@(int64_t)VIEW_LIST_TEXT_BUDGET
group_cap@view_list_totals.c@totals->groups >= VIEW_LIST_GROUPS_CAP@totals->groups > VIEW_LIST_GROUPS_CAP
nearly_full@view_list_checks.c@capacity * VIEW_LIST_NEARLY_FULL_PERCENT@capacity * (VIEW_LIST_NEARLY_FULL_PERCENT + 1)
LIST
git -C "$root" status --short systems/money/invoices/view_list/src
