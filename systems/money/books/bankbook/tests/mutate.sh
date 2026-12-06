#!/bin/bash
# usage: [ONLY=<regex of names>] mutate.sh <worktree>; each mutation of a fact read by the views must fail bankbook_label_test
root=${1:-$PWD}
src=$root/systems/money/books/bankbook/src
target=//systems/money/books/bankbook:bankbook_label_test_results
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
    git -C "$root" checkout -- systems/money/books/bankbook/src
done <<'LIST'
label_absent@bankbook_select.c@    if (held == NULL) return false;@    if (held == NULL) return true;
label_room@bankbook_select.c@held->label_len < BOOKS_LABEL_MAX ? held->label_len : BOOKS_LABEL_MAX@held->label_len
label_cleared@bankbook_select.c@    *label = (core_str_t){NULL, 0};\n    if (held == NULL) return false;@    if (held == NULL) return false;
LIST
git -C "$root" status --short systems/money/books/bankbook/src
