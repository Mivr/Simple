#!/bin/bash
# usage: [ONLY=<regex of names>] mutate.sh <worktree>; each mutation of a fact read by the views must fail monthend_facts_test
root=${1:-$PWD}
src=$root/systems/money/books/monthend/src
target=//systems/money/books/monthend:monthend_facts_test_results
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
    git -C "$root" checkout -- systems/money/books/monthend/src
done <<'LIST'
class_past_last@monthend_table.c@class_kind > BOOKS_CLASS_MAX ? (uint8_t)BOOKS_CLASS_NONE : class_kind@class_kind
waive_action@monthend_table.c@mark != NULL && mark->action == BOOKS_MARK_WAIVE@mark != NULL
all_devices@monthend_table.c@.report = BOOKS_REPORT_BOTH};\n    if (monthend_waived(months, &key)) return true;\n    key.subject@.report = BOOKS_REPORT_BOTH};\n    key.subject
device_both@monthend_table.c@    key.subject = device;\n    if (monthend_waived(months, &key)) return true;@    key.subject = device;
kind_only@monthend_table.c@    key.report = kind;\n    return monthend_waived(months, &key);@    key.report = kind;\n    return false;
LIST
git -C "$root" status --short systems/money/books/monthend/src
