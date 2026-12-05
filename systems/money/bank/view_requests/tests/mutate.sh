#!/bin/bash
# usage: mutate.sh <worktree>; each mutation must fail a directed test and the fuzz
root=${1:-$PWD}
src=$root/systems/money/bank/view_requests/src
pkg=//systems/money/bank/view_requests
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
    gate/tools/buck2 build $pkg:view_requests_fuzz__bin --target-platforms toolchains//:linux_fuzz --show-full-output 2>/dev/null | awk '{print $2}' > "${TMPDIR:-.}/fuzzbin"
    (cd "${TMPDIR:-.}" && setarch -R "$(cat fuzzbin)" -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048 >/dev/null 2>&1) && fuzz=survived || fuzz=killed
    unset GIT_DIR
    echo "$1: tests $tests, fuzz $fuzz"
}
while IFS='@' read -r name file from to; do
    mutate "$file" "$from" "$to"
    run "$name"
    git -C "$root" checkout -- systems/money/bank/view_requests/src
done <<'LIST'
tool_range@view_requests_plan.c@tool > VIEW_REQUESTS_TOOL_CANCEL) return view_requests_broken();@tool > VIEW_REQUESTS_TOOL_CANCEL + 1u) return view_requests_broken();
text_bytes@view_requests_plan.c@    if (answered->text_bytes != subject->text.len) return view_requests_broken();@
overdue@view_requests_line.c@subject->today > record->due_day@subject->today >= record->due_day
page_limit@view_requests_list.c@if (rows_shown(builder) <= listing->limit) continue;@if (rows_shown(builder) <= listing->limit + 1u) continue;
sum_warning@view_requests_done.c@if (sum == answered->amount_cents) return;@if (sum != answered->amount_cents) return;
offset_range@view_requests_check.c@if (answered->offset > BANK_REQUESTS_MAX) return false;@
noun_one@view_requests_list.c@matched == 1u ? noun->one : noun->many@matched == 2u ? noun->one : noun->many
archived@view_requests_line.c@(payee->flags & BANK_BENEFICIARY_ARCHIVED) != 0@(payee->flags & BANK_BENEFICIARY_ARCHIVED) == 0
closed_paid@view_requests_refuse.c@record->status == MONEY_BANK_PAID, record->paid_day@record->status != MONEY_BANK_PAID, record->paid_day
link_words@view_requests_done.c@there is no room left for its texts@there is no space left for its texts
not_recorded@view_requests_plan.c@ || answered->call.ticket.tool == VIEW_REQUESTS_TOOL_LIST@
person_number@view_requests_line.c@rows_literal(builder, "person ");@rows_literal(builder, "person #");
incomplete@view_requests_line.c@rows_literal(builder, "(reason incomplete)");@rows_literal(builder, "(no reason)");
paid_day@view_requests_check.c@tool == VIEW_REQUESTS_TOOL_CANCEL || view_requests_day_holds(answered->paid_day)@true
refused_tools@view_requests_plan.c@if (tool == VIEW_REQUESTS_TOOL_LIST || tool == VIEW_REQUESTS_TOOL_REQUEST_PAYMENT) return view_requests_broken();@if (tool == VIEW_REQUESTS_TOOL_LIST) return view_requests_broken();
other_iban@view_requests_refuse.c@" names IBAN "@" names iban "
closed_record@view_requests_refuse.c@answered->module_reason != BANK_PAYREQ_REJECT_NOT_REQUESTED@answered->module_reason == BANK_PAYREQ_REJECT_NOT_REQUESTED
iban_clamp@view_requests_line.c@record->iban_len > BANK_IBAN_MAX ? (size_t)BANK_IBAN_MAX@record->iban_len > BANK_IBAN_MAX + 1u ? (size_t)BANK_IBAN_MAX
list_order@view_requests_list.c@view_requests_put_request_line(builder, subject, subject->scratch->page[position]);@view_requests_put_request_line(builder, subject, subject->scratch->page[position == 0u ? 0u : position - 0u]);
LIST
git -C "$root" status --short systems/money/bank/view_requests/src
