#!/bin/bash
# usage: [ONLY=<regex of names>] mutate.sh <worktree>; each mutation of a guard must fail books_labels_test or books_labels_held_test
root=${1:-$PWD}
src=$root/systems/money/books/books_labels/src
targets="//systems/money/books/books_labels:books_labels_test_results //systems/money/books/books_labels:books_labels_held_test_results"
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
    local results tests=survived
    cd "$root"
    results=$(GIT_DIR=/nonexistent-for-buck2-identity gate/tools/buck2 build $targets --target-platforms toolchains//:linux_release --show-full-output 2>/dev/null | awk '{print $2}')
    for file in $results; do
        if [ -f "$file" ] && grep -q '"status":"fail"' "$file"; then tests=killed; fi
    done
    echo "$1: tests $tests"
}
while IFS='@' read -r name file from to; do
    [[ -z ${ONLY:-} || $name =~ $ONLY ]] || continue
    mutate "$file" "$from" "$to"
    run "$name"
    git -C "$root" checkout -- systems/money/books/books_labels/src
done <<'LIST'
account_empty@books_labels_names.c@uint32_t account) {\n    if (label.ptr == NULL || label.len == 0u) {@uint32_t account) {\n    if (label.ptr == NULL) {
held_absent@books_labels_names.c@    if (label.ptr == NULL) {@    if (label.len == 0u) {
device_empty@books_labels_names.c@uint32_t device) {\n    if (label.ptr == NULL || label.len == 0u) {@uint32_t device) {\n    if (label.ptr == NULL) {
person_nobody@books_labels_names.c@    if (person == 0u) {@    if (person == 9u) {
person_name@books_labels_names.c@    if (name.len > 0u) {@    if (name.ptr != NULL) {
vendor_past@books_labels_names.c@books_labels_vendors[vendor] : "other";@books_labels_vendors[vendor] : "daisy";
register_past@books_labels_names.c@books_labels_registers[register_kind] : "other";@books_labels_registers[register_kind] : "bar";
invoice_kind_past@books_labels_names.c@return core_str_from_cstr(kind < count ? books_labels_invoice_kinds[kind] : "");@return core_str_from_cstr(kind < count ? books_labels_invoice_kinds[kind] : "proforma");
kind_vat@books_labels_names.c@kind == BOOKS_LABELS_REPORT_VAT ? "vat"@kind != BOOKS_LABELS_REPORT_PAYMENTS ? "vat"
rate_cents@books_labels_names.c@(char)('0' + rate % BOOKS_LABELS_TENS), 0}@(char)('0' + rate % BOOKS_LABELS_HUNDRED), 0}
printed_journal@books_labels_held.c@    if (report->file == 0u) {@    if (report->file == 1u) {
printed_checked@books_labels_held.c@    if (!report->checked && report->to_check != 0u)@    if (report->to_check != 0u)
zsum_none@books_labels_held.c@    if (report->z_count == 0u) {@    if (report->z_count == 1u) {
held_join@books_labels_held.c@        if (index > 0u) rows_literal@        if (index > 1u) rows_literal
held_lev@books_labels_held.c@        if (report->lev) rows_literal@        if (report->zsum) rows_literal
held_waived@books_labels_held.c@held->waived ? "waived" : "missing"@"missing"
held_none@books_labels_held.c@    if (held->count == 0u) rows_literal@    if (held->count <= 1u) rows_literal
subject_none@books_labels_held.c@    if (waiver->subject == 0u) return;\n@
subject_account@books_labels_held.c@    if (waiver->of_account) {@    if (!waiver->of_account) {
subject_both@books_labels_held.c@    if (waiver->report == BOOKS_LABELS_REPORT_BOTH) return;\n@
LIST
git -C "$root" status --short systems/money/books/books_labels/src
