#!/bin/bash
# usage: [ONLY=<regex of names>] mutate.sh <worktree>; each mutation must fail a directed test and the repeatable fuzz run
root=${1:-$PWD}
src=$root/systems/money/books/view_export/src
pkg=//systems/money/books/view_export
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
    local results tests=survived fuzz=survived bin
    cd "$root"
    export GIT_DIR=/nonexistent-for-buck2-identity
    results=$(gate/tools/buck2 build $pkg/... --target-platforms toolchains//:linux_release --show-full-output 2>/dev/null | awk '$1 ~ /_results$/ {print $2}')
    [ -z "$results" ] && tests=killed
    for file in $results; do
        if [ -f "$file" ] && grep -q '"status":"fail"' "$file"; then tests=killed; fi
    done
    bin=$(gate/tools/buck2 build $pkg:view_export_fuzz__bin --target-platforms toolchains//:linux_fuzz --show-full-output 2>/dev/null | awk '{print $2}')
    unset GIT_DIR
    if [ -z "$bin" ]; then
        fuzz=killed
    else
        (cd "${TMPDIR:-.}" && setarch -R "$bin" -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048 >/dev/null 2>&1) || fuzz=killed
    fi
    echo "$1: tests $tests, fuzz $fuzz"
}
while IFS='@' read -r name file from to; do
    [[ -z ${ONLY:-} || $name =~ $ONLY ]] || continue
    mutate "$file" "$from" "$to"
    run "$name"
    git -C "$root" checkout -- systems/money/books/view_export/src
done <<'LIST'
ownership@view_export_on.c@if (answered->call.ticket.tool != VIEW_EXPORT_TOOL) return@if (answered->call.ticket.tool != VIEW_EXPORT_TOOL && answered->call.ticket.tool != 17u) return
text_bytes@view_export_on.c@    if (answered->text_bytes != tail_bytes) return view_export_broken();\n@
empty_text@view_export_on.c@    if (tail_bytes == 0u) return view_export_broken();\n@
tail_on_read@view_export_on.c@if (tail_bytes != 0u || !view_export_readable@if (!view_export_readable
first_of_month@view_export_on.c@&& eutime_month_first(day) == day;@;
refusal_reason@view_export_on.c@ && answered->reason == BOOKS_MONTHEND_REJECT_NOT_CLOSED) {@) {
closed_only@view_export_on.c@    if (!monthend_month_closed(subject->reads.months, answered->month_day)) return view_export_broken();\n@
refusal_words@view_export_on.c@ is not closed; close it first.@ is not closed.
budget@view_export_csv.c@> VIEW_EXPORT_TEXT_BUDGET - VIEW_EXPORT_NOT_SHOWN_RESERVE@> VIEW_EXPORT_TEXT_BUDGET
skip_offset@view_export_csv.c@if (index < csv->offset) {@if (index <= csv->offset) {
next_offset@view_export_csv.c@(uint64_t)csv->offset + csv->shown@(uint64_t)csv->shown
sticky@view_export_csv.c@if (csv->not_shown > 0u || rows_shown@if (rows_shown
quote_semicolon@view_export_csv.c@if (byte == ';' || byte == '"'@if (byte == '"'
quote_double@view_export_csv.c@        rows_literal(csv->builder, "\"");\n        start = place + 1u;@        start = place + 1u;
blank_date@view_export_csv.c@    if (day != 0) words_put_date@    words_put_date
value_day@view_export_bank.c@line->value_day != 0 ? line->value_day : line->booked_day@line->value_day
balance@view_export_bank.c@    if (line->balance_cents != BANKBOOK_NO_BALANCE) view_export_csv_amount@    view_export_csv_amount
out_sum@view_export_bank.c@if (euro < 0) csv->out_cents += euro;@if (euro < 0) csv->out_cents -= euro;
matched_euro@view_export_bank.c@        facts.has_euro = 1;\n@
void_line@view_export_bank.c@if (line->void_reason != 0u || eutime_month_first@if (eutime_month_first
join@view_export_explain.c@core_str_from_cstr(" + ")@core_str_from_cstr(" & ")
card_night@view_export_explain.c@reason == BOOKS_REASON_CARD_INCOME && member->night != 0@reason == BOOKS_REASON_CARD_INCOME
other_note@view_export_explain.c@    if (reason == BOOKS_REASON_OTHER) {@    if (reason == BOOKS_REASON_FEE) {
transfer_window@view_export_explain.c@mine->booked_day + VIEW_EXPORT_TRANSFER_DAYS@mine->booked_day + VIEW_EXPORT_TRANSFER_DAYS - 1
transfer_account@view_export_explain.c@theirs->account == mine->account || @
transfer_sign@view_export_explain.c@return mine_euro == -theirs_euro;@return mine_euro == theirs_euro;
transfer_both@view_export_explain.c@        if (view_export_own_transfer_match(reads, found[place])) return true;@        return found[place] != 0u;
transfer_label@view_export_explain.c@if (label.ptr == NULL || label.len == 0u) {@if (label.ptr == NULL) {
documented@view_export_cash.c@members[place]->kind == BOOKS_MEMBER_REASON && members[place]->reason != BOOKS_REASON_UNDOCUMENTED@members[place]->kind == BOOKS_MEMBER_REASON
cash_in@view_export_cash.c@    if (record->direction == LEDGER_SHARED_IN) return true;\n@
cash_voided@view_export_cash.c@if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0u || eutime@if (eutime
undocumented_balanced@view_export_cash.c@ || (record->flags & RECON_MATCH_BALANCED) == 0u) return false;@) return false;
undocumented_month@view_export_cash.c@ && eutime_month_first(money->night) == month;@;
count_month@view_export_cash.c@if (eutime_month_first(count->night) == csv->month) view_export_put_count@view_export_put_count
count_difference@view_export_cash.c@count->counted_cents - count->book_cents@count->book_cents - count->counted_cents
paid_money@view_export_purchases.c@money->kind == BOOKS_MEMBER_LINE ? "bank" : "cash"@money->kind == BOOKS_MEMBER_CASH ? "bank" : "cash"
paid_ref@view_export_purchases.c@if (record->paid_by == INVOICES_PAID_BY_REQUEST || @if (
gross_sum@view_export_purchases.c@        csv->in_cents += euro;\n@
no_class@view_export_purchases.c@if (class_kind != BOOKS_CLASS_NONE) view_export_csv_text@view_export_csv_text
number_dash@view_export_put.c@return view_export_alphanumeric(byte) || byte == '-';@return view_export_alphanumeric(byte);
lower_extension@view_export_put.c@byte >= 'A' && byte <= 'Z' ? (char)(byte - 'A' + 'a') : byte@byte
mime_word@view_export_put.c@{"bin", "pdf", "jpg", "xlsx", "docx", "bin"}@{"bin", "pdf", "jpg", "xls", "docx", "bin"}
source_file@view_export_files.c@    if (source) rows_literal(csv->builder, "-source");\n@
void_statement_file@view_export_files.c@        if (held == NULL || held->void_reason != 0u) continue;\n        view_export_statement_file@        if (held == NULL) continue;\n        view_export_statement_file
vat_tail@view_export_fiscal.c@    view_export_csv_empty(csv, BOOKS_AMOUNTS);\n@    view_export_csv_empty(csv, BOOKS_AMOUNTS - 1u);\n
receipts_mirror@view_export_fiscal.c@if (record->mirror != BOOKS_MIRROR_POS ||\n@if (\n
last_statement@view_export_lists.c@held->to_day >= last->to_day@held->to_day <= last->to_day
statement_list@view_export_lists.c@        separator = ", ";\n@        separator = "; ";\n
active_account@view_export_lists.c@        if (bankbook_active(reads->book, &range)) view_export_put_account_line@        view_export_put_account_line
active_device@view_export_lists.c@        if (fiscal_active(reads->fiscal, (uint8_t)device, month)) view_export_put_device_line@        if (fiscal_device(reads->fiscal, (uint8_t)device) != NULL) view_export_put_device_line
close_count@view_export_manifest.c@" (close "@" (closed "
waiver_only@view_export_manifest.c@ && mark->action == BOOKS_MARK_WAIVE) view_export_put_waiver@) view_export_put_waiver
waiver_account@view_export_manifest.c@.of_account = mark->item == BOOKS_ITEM_STATEMENTS@.of_account = mark->item == BOOKS_ITEM_FISCAL
transit_none@view_export_manifest.c@In transit: none.@In transit: nothing.
LIST
git -C "$root" status --short systems/money/books/view_export/src
