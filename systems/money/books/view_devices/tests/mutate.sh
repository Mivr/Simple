#!/bin/bash
# usage: mutate.sh <worktree>; each mutation must fail a directed test and the fuzz
root=${1:-$PWD}
src=$root/systems/money/books/view_devices/src
pkg=//systems/money/books/view_devices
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
    gate/tools/buck2 build $pkg:view_devices_fuzz__bin --target-platforms toolchains//:linux_fuzz --show-full-output 2>/dev/null | awk '{print $2}' > "${TMPDIR:-.}/fuzzbin"
    (cd "${TMPDIR:-.}" && setarch -R "$(cat fuzzbin)" -seed=1 -runs=200000 -reload=0 >/dev/null 2>&1) && fuzz=survived || fuzz=killed
    unset GIT_DIR
    echo "$1: tests $tests, fuzz $fuzz"
}
while IFS='@' read -r name file from to; do
    mutate "$file" "$from" "$to"
    run "$name"
    git -C "$root" checkout -- systems/money/books/view_devices/src
done <<'LIST'
ownership@view_devices_on.c@tool <= VIEW_DEVICES_LAST_TOOL;@tool <= VIEW_DEVICES_LAST_TOOL + 1u;
text_bytes@view_devices_on.c@    if (answered->text_bytes != tail_bytes) return view_devices_broken();@
empty_text@view_devices_on.c@    if (tail_bytes == 0u) return view_devices_broken();@
reads@view_devices_on.c@    return reads->fiscal != NULL && reads->months != NULL && reads->sales != NULL;@    return reads->fiscal != NULL && reads->months != NULL;
month_bound@view_devices_on.c@answered->month_day > BOOKS_DAY_MAX) return view_devices_broken();@answered->month_day > BOOKS_DAY_MAX + 1) return view_devices_broken();
semicolon@view_devices_words.c@    case BOOKS_FISCAL_REJECT_PERSON_DECIDED: return true;@    case BOOKS_FISCAL_REJECT_PERSON_DECIDED: return false;
nothing_changed@view_devices_words.c@"; nothing changed.\n");@"; nothing changed\n");
person@view_devices_words.c@"; give checked true to replace it"@"; give checked to replace it"
journal@view_devices_device.c@"journal"@"journals"
waiver@view_devices_device.c@mark->action == BOOKS_MARK_WAIVE;@mark->action != BOOKS_MARK_WITHDRAW;
tolerance@view_devices_register.c@<= FISCAL_TOLERANCE_CENTS) continue;@< FISCAL_TOLERANCE_CENTS) continue;
outside_tolerance@view_devices_outside.c@> FISCAL_TOLERANCE_CENTS) return true;@>= FISCAL_TOLERANCE_CENTS) return true;
no_figures@view_devices_write.c@"No figures wait for a check.\n"@"No figures wait.\n"
sales@view_devices_register.c@"  Not available: sales.\n"@"  Not available.\n"
LIST
git -C "$root" status --short systems/money/books/view_devices/src
