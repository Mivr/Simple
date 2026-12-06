#!/bin/bash
# usage: mutate.sh <worktree>; each mutation must fail a directed test and the repeatable fuzz run
root=${1:-$PWD}
src=$root/systems/money/books/view_pnl/src
pkg=//systems/money/books/view_pnl
mutate() {
    local file=$1 from=$2 to=$3
    python3 -I - "$src/$file" "$from" "$to" <<'PY'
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
    gate/tools/buck2 build $pkg:view_pnl_fuzz__bin --target-platforms toolchains//:linux_fuzz --show-full-output 2>/dev/null | awk '{print $2}' > "${TMPDIR:-.}/fuzzbin"
    (cd "${TMPDIR:-.}" && setarch -R "$(cat fuzzbin)" -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048 >/dev/null 2>&1) && fuzz=survived || fuzz=killed
    unset GIT_DIR
    echo "$1: tests $tests, fuzz $fuzz"
}
while IFS='@' read -r name file from to; do
    mutate "$file" "$from" "$to"
    run "$name"
    git -C "$root" checkout -- systems/money/books/view_pnl/src
done <<'LIST'
ownership@view_pnl_on.c@return tool == VIEW_PNL_TOOL_CLASS || tool == VIEW_PNL_TOOL_PNL;@return tool == VIEW_PNL_TOOL_CLASS || tool == VIEW_PNL_TOOL_PNL || tool == VIEW_PNL_TOOL_PNL + 1;
text_bytes@view_pnl_on.c@    if (answered->text_bytes != tail_bytes) return view_pnl_broken();@
view_range@view_pnl_on.c@answered->view <= BOOKS_VIEW_BOTH;@answered->view <= BOOKS_VIEW_BOTH + 1;
class_range@view_pnl_on.c@answered->supplier_class > BOOKS_CLASS_MAX@answered->supplier_class > BOOKS_CLASS_MAX + 1
eik_length@view_pnl_on.c@text.len != VIEW_PNL_EIK_SHORT && text.len != VIEW_PNL_EIK_LONG@text.len < VIEW_PNL_EIK_SHORT
month_rule@view_pnl_class.c@int32_t month = monthcheck_invoice_month_issued(reads->invoices, invoice);@int32_t month = monthcheck_invoice_month(reads->invoices, invoice);
counted@view_pnl_sums.c@if (monthcheck_invoice_counted(reads->invoices, invoice, month)) view_pnl_add_purchase@if (monthcheck_invoice_month_issued(reads->invoices, invoice) == month) view_pnl_add_purchase
credit_note@view_pnl_sums.c@record->kind == INVOICES_KIND_CREDIT_NOTE@record->kind == INVOICES_KIND_DEBIT_NOTE
fee_invoice@view_pnl_sums.c@        figures->fee_invoices++;@        figures->not_counted++;
stored_class@view_pnl_sums.c@    return class_kind > BOOKS_CLASS_MAX ? (uint8_t)BOOKS_CLASS_NONE : class_kind;@    return class_kind;
fee_member@view_pnl_sums.c@(match->flags & RECON_MATCH_BALANCED) == 0@(match->flags & RECON_MATCH_BALANCED) != 0
tips_label@view_pnl_pnl.c@Tips collected (group A)@Tips collected (group B)
header@view_pnl_pnl.c@accounting      real@accounting       real
semicolon@view_pnl_class.c@"; nothing changed.\n"@" nothing changed.\n"
tie@view_pnl_class.c@record->issued_day < latest_day@record->issued_day <= latest_day
listed_before@view_pnl_class.c@ || view_pnl_listed_before(reads, eik, invoice, month)@
removed@view_pnl_class.c@"Removed the class of " : "Set "@"Removed class of " : "Set "
vat_refunded@view_pnl_notes.c@VAT refunded by the tax office: @VAT refunded to the tax office: 
card_other@view_pnl_notes.c@view_pnl_sum(acquired->amount_cents, acquired->other_cents)@acquired->amount_cents
shift_pay@view_pnl_notes.c@held.shift_pay_cents == 0 && paid == 0@held.shift_pay_cents == 0 || paid == 0
real_notes@view_pnl_notes.c@bool real = subject->answered->view != BOOKS_VIEW_ACCOUNTING;@bool real = subject->answered->view == BOOKS_VIEW_REAL;
sales_net@view_pnl_sales.c@return view_pnl_sub(net, month->vat[FISCAL_VAT_TOTAL]);@return net;
source_order@view_pnl_sales.c@if (mirror != BOOKS_MIRROR_POS && !summed && printed) from |= VIEW_PNL_FROM_PRINTED;@if (mirror != BOOKS_MIRROR_POS && printed) from |= VIEW_PNL_FROM_PRINTED;
LIST
git -C "$root" status --short systems/money/books/view_pnl/src
