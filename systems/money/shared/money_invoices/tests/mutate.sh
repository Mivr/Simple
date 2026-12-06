#!/bin/bash
# usage: [ONLY=<regex of names>] mutate.sh <worktree>; each mutation must fail a directed test of this module
root=${1:-$PWD}
src=$root/systems/money/shared/money_invoices/src
pkg=//systems/money/shared/money_invoices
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
    gate/tools/buck2 test $pkg:money_invoices_kinds_test --target-platforms toolchains//:linux_release >/dev/null 2>&1 && tests=survived || tests=killed
    unset GIT_DIR
    echo "$1: tests $tests"
}
while IFS='@' read -r name file from to; do
    [[ -z ${ONLY:-} || $name =~ $ONLY ]] || continue
    mutate "$file" "$from" "$to"
    run "$name"
    git -C "$root" checkout -- systems/money/shared/money_invoices/src
done <<'LIST'
kind_bound@money_invoices_kinds.c@kind >= sizeof kind_names / sizeof kind_names[0]@kind > sizeof kind_names / sizeof kind_names[0]
kind_zero@money_invoices_kinds.c@kind == 0 ||@kind == 1 ||
LIST
git -C "$root" status --short systems/money/shared/money_invoices/src
