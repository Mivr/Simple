#!/bin/bash
# usage: [ONLY=<regex of names>] mutate.sh <worktree>; each mutation of a fact read by the views must fail fiscal_held_test
root=${1:-$PWD}
src=$root/systems/money/books/fiscal/src
target=//systems/money/books/fiscal:fiscal_held_test_results
export BUCK2_BIN=${BUCK2_BIN:-/home/mihail/orca-docker/dev-image/buck2}
mutate() {
    local file=$1 from=$2 to=$3
    /usr/bin/python3 -I - "$src/$file" "$from" "$to" <<'PY'
import sys
path, old, new = (value.replace("\\n", "\n") for value in sys.argv[1:4])
text = open(path).read()
assert text.count(old) == 1, old
open(path, "w").write(text.replace(old, new))
PY
}
run() {
    local results tests
    cd "$root"
    results=$(GIT_DIR=/nonexistent-for-buck2-identity gate/tools/buck2 build $target --target-platforms toolchains//:linux_release --show-full-output 2>/dev/null | awk '{print $2}')
    if [ -f "$results" ] && grep -q '"status":"fail"' "$results"; then tests=killed; else tests=survived; fi
    echo "$1: tests $tests"
}
while IFS='@' read -r name file from to; do
    [[ -z ${ONLY:-} || $name =~ $ONLY ]] || continue
    mutate "$file" "$from" "$to"
    run "$name"
    git -C "$root" checkout -- systems/money/books/fiscal/src
done <<'LIST'
device_empty_label@fiscal_select.c@if (held == NULL || held->label_len == 0u) return (core_str_t){NULL, 0};@if (held == NULL) return (core_str_t){NULL, 0};
device_label_room@fiscal_select.c@held->label_len < BOOKS_DEVICE_LABEL_MAX ? held->label_len : BOOKS_DEVICE_LABEL_MAX@held->label_len
held_order@fiscal_select.c@{BOOKS_REPORT_PRINTED, BOOKS_REPORT_ZSUM}@{BOOKS_REPORT_ZSUM, BOOKS_REPORT_PRINTED}
held_currency_order@fiscal_select.c@{FISCAL_HELD_EUR, FISCAL_HELD_BGN}@{FISCAL_HELD_BGN, FISCAL_HELD_EUR}
held_cap@fiscal_select.c@&& count < cap;@&& count <= cap;
held_found@fiscal_select.c@            if (held[count] != NULL) count++;@            count++;
LIST
git -C "$root" status --short systems/money/books/fiscal/src
