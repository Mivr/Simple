#!/bin/bash
# usage: [ONLY=<regex of names>] mutate.sh <worktree>; each mutation must fail a directed test of this library
root=${1:-$PWD}
src=$root/systems/money/invoices/invoices_lines/src
pkg=//systems/money/invoices/invoices_lines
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
    local tests
    cd "$root"
    export GIT_DIR=/nonexistent-for-buck2-identity
    gate/tools/buck2 test $pkg/... --target-platforms toolchains//:linux_release >/dev/null 2>&1 && tests=survived || tests=killed
    unset GIT_DIR
    echo "$1: tests $tests"
}
while IFS='@' read -r name file from to; do
    [[ -z ${ONLY:-} || $name =~ $ONLY ]] || continue
    mutate "$file" "$from" "$to"
    run "$name"
    git -C "$root" checkout -- systems/money/invoices/invoices_lines/src
done <<'LIST'
nearly_full@invoices_lines_checks.c@capacity * INVOICES_LINES_NEARLY_FULL_PERCENT@capacity * (INVOICES_LINES_NEARLY_FULL_PERCENT + 1)
singular@invoices_lines_text.c@count == 1u ? one : many@count <= 1u ? one : many
hex_nibble@invoices_lines_text.c@bytes[index] >> 4@bytes[index] >> 3
due_today@invoices_lines_pay.c@world->today <= due@world->today < due
field_separator@invoices_lines_text.c@if (!first) rows_literal(builder, ", ");@if (first) rows_literal(builder, ", ");
request_word@invoices_lines_pay.c@rows_literal(builder, "cancelled")@rows_literal(builder, "paid")
LIST
git -C "$root" status --short systems/money/invoices/invoices_lines/src
