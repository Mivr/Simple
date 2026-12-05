#!/bin/bash
# usage: [ONLY=<regex of names>] mutate.sh <worktree>; each mutation must fail a directed test and the fuzz
root=${1:-$PWD}
src=$root/systems/money/invoices/view_files/src
pkg=//systems/money/invoices/view_files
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
    gate/tools/buck2 build $pkg:view_files_fuzz__bin --target-platforms toolchains//:linux_fuzz --show-full-output 2>/dev/null | awk '{print $2}' > "${TMPDIR:-.}/fuzzbin"
    (cd "${TMPDIR:-.}" && setarch -R "$(cat fuzzbin)" -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048 >/dev/null 2>&1) && fuzz=survived || fuzz=killed
    unset GIT_DIR
    echo "$1: tests $tests, fuzz $fuzz"
}
while IFS='@' read -r name file from to; do
    [[ -z ${ONLY:-} || $name =~ $ONLY ]] || continue
    mutate "$file" "$from" "$to"
    run "$name"
    git -C "$root" checkout -- systems/money/invoices/view_files/src
done <<'LIST'
list_include_flag@view_files_holds.c@answered->include_unreadable <= 1u@answered->include_unreadable <= 2u
tail_length@view_files_on.c@parts != tail_bytes@parts > tail_bytes
file_drive_length@view_files_holds.c@answered->path_len == 0u || answered->drive_id_len == 0u@answered->path_len == 0u
file_flags@view_files_holds.c@return answered->result == INVOICES_RESULT_UNCHANGED || answered->flags == 0u;@return true;
same_copy@view_files_file.c@if (!view_files_same_copy(subject, answered->invoice)) view_files_put_copy(builder, subject);@
incomplete_flag@view_files_file.c@(answered->flags & INVOICES_FILES_TEXT_INCOMPLETE) != 0u@(answered->flags & INVOICES_FILES_TOPPED_UP) != 0u
topped_flag@view_files_file.c@if ((answered->flags & INVOICES_FILES_TOPPED_UP) != 0u) view_files_put_warning(builder, subject);@
ibans_flag@view_files_reading.c@(answered->flags & INVOICES_FILES_IBANS_FULL) != 0u@(answered->flags & INVOICES_FILES_TEXT_INCOMPLETE) != 0u
reading_warning@view_files_reading.c@if (answered->result == INVOICES_RESULT_DONE) view_files_put_warning(builder, view_subject);@
reading_state_range@view_files_holds.c@answered->reading_state > INVOICES_SKIPPED@answered->reading_state >= INVOICES_SKIPPED
needs_record@view_files_holds.c@(!needs || money_invoices_exists@(needs || money_invoices_exists
offset_skip@view_files_waiting.c@index++ < subject->answered->offset@index++ <= subject->answered->offset
page_budget@view_files_waiting.c@(int64_t)VIEW_FILES_TEXT_BUDGET - VIEW_FILES_NOT_SHOWN_RESERVE@(int64_t)VIEW_FILES_TEXT_BUDGET
include_unreadable@view_files_waiting.c@(subject->answered->include_unreadable != 0u && state == INVOICES_UNREADABLE)@(subject->answered->include_unreadable == 0u && state == INVOICES_UNREADABLE)
tool_outside@view_files_on.c@    if (event->call.ticket.tool > VIEW_FILES_TOOL_SUBMIT_READING) return;@
full_text@view_files_file.c@if (reason != INVOICES_REJECT_FULL) {@if (reason == INVOICES_REJECT_FULL) {
nearly_full@view_files_checks.c@capacity * VIEW_FILES_NEARLY_FULL_PERCENT@capacity * (VIEW_FILES_NEARLY_FULL_PERCENT + 1)
LIST
git -C "$root" status --short systems/money/invoices/view_files/src
