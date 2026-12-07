#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

enum { DUE_STATEMENTS = 2, DUE_FISCAL = 7, DUE_UNMATCHED = 8, DUE_MONTH_OPEN = 10 };

typedef struct monthcheck_watch {
    monthcheck_inputs inputs;
    const monthcheck_raises *raises;
    ev_out *out;
    int32_t today;
    int32_t first_month;
    monthcheck_scope scope;
} monthcheck_watch;

static bool numbered_free(const monthcheck_watch *watch, uint16_t kind, uint8_t number) {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    monthcheck_numbered_subject(subject, number, watch->scope.month);
    return monthcheck_free_pair(watch->raises, kind, subject);
}

static bool month_free(const monthcheck_watch *watch, uint16_t kind, int32_t month, uint8_t closes) {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    monthcheck_month_subject(subject, month, closes);
    return monthcheck_free_pair(watch->raises, kind, subject);
}

static bool rule_statements(const monthcheck_watch *watch) {
    monthcheck_item gap;
    uint32_t used = monthcheck_accounts_used(watch->inputs.bank);
    if (watch->today < watch->scope.next_month + DUE_STATEMENTS) return false;
    if (monthcheck_waived(&watch->scope, BOOKS_ITEM_STATEMENTS, 0, 0)) return false;
    for (uint8_t account = 1; account <= used; account++) {
        if (!numbered_free(watch, BOOKS_NOTIFY_STATEMENT_MISSING, account)) continue;
        if (!monthcheck_account_failing(&watch->scope, account, &gap)) continue;
        if (monthcheck_waived(&watch->scope, BOOKS_ITEM_STATEMENTS, account, BOOKS_REPORT_BOTH)) continue;
        return monthcheck_raise_numbered(watch->out, BOOKS_NOTIFY_STATEMENT_MISSING, account, watch->scope.month);
    }
    return false;
}

static bool rule_fiscal(const monthcheck_watch *watch) {
    monthcheck_item gap;
    bool waiver_used = false;
    if (watch->today < watch->scope.next_month + DUE_FISCAL) return false;
    if (monthcheck_waived(&watch->scope, BOOKS_ITEM_FISCAL, 0, 0)) return false;
    for (uint8_t device = 1; fiscal_device(watch->inputs.fiscal, device) != NULL; device++) {
        if (!numbered_free(watch, BOOKS_NOTIFY_FISCAL_MISSING, device)) continue;
        if (!monthcheck_device_failing(&watch->scope, device, &waiver_used, &gap)) continue;
        return monthcheck_raise_numbered(watch->out, BOOKS_NOTIFY_FISCAL_MISSING, device, watch->scope.month);
    }
    return false;
}

static bool money_open(const monthcheck_watch *watch) {
    monthcheck_item matched;
    monthcheck_item cash;
    memset(&matched, 0, sizeof matched);
    memset(&cash, 0, sizeof cash);
    if (!monthcheck_item_matched(&watch->scope, &matched) || !monthcheck_item_cash(&watch->scope, &cash)) return false;
    if (cash.state == MONTHCHECK_OPEN) return true;
    return matched.state == MONTHCHECK_OPEN && matched.code != MONTHCHECK_CODE_NO_ACCOUNT;
}

static bool rule_unmatched(const monthcheck_watch *watch) {
    recon_open open;
    monthcheck_month_raise raise = {.lead = "Unmatched money ", .rest = "", .month = watch->scope.month,
                                    .kind = BOOKS_NOTIFY_UNMATCHED};
    if (watch->today < watch->scope.next_month + DUE_UNMATCHED) return false;
    if (!month_free(watch, BOOKS_NOTIFY_UNMATCHED, raise.month, 0) || !money_open(watch)) return false;
    if (!monthcheck_open_money(&watch->scope, &open)) return false;
    raise.amount_cents = monthcheck_sum(open.lines_cents, open.entries_cents);
    return monthcheck_raise_month(watch->out, &raise);
}

static bool rule_month_open(const monthcheck_watch *watch) {
    monthcheck_month_raise raise = {.lead = "Month ", .rest = " not closed", .month = watch->scope.month,
                                    .kind = BOOKS_NOTIFY_MONTH_OPEN};
    if (watch->today < watch->scope.next_month + DUE_MONTH_OPEN) return false;
    if (!month_free(watch, BOOKS_NOTIFY_MONTH_OPEN, raise.month, 0) || monthcheck_month_closed(&watch->scope)) {
        return false;
    }
    return monthcheck_raise_month(watch->out, &raise);
}

static bool rule_changed_month(const monthcheck_watch *watch, int32_t month) {
    monthcheck_scope scope;
    const monthend_month_row *row = monthend_month_of(watch->inputs.months, month);
    monthcheck_month_raise raise = {.lead = "Closed month ", .rest = " changed", .month = month,
                                    .kind = BOOKS_NOTIFY_CLOSED_CHANGED};
    if (row == NULL || row->state != MONTHEND_STATE_CLOSED) return false;
    raise.closes = row->closes;
    if (!month_free(watch, BOOKS_NOTIFY_CLOSED_CHANGED, month, row->closes)) return false;
    if (!monthcheck_scope_of(&watch->inputs, month, &scope) || !monthcheck_changed(&scope)) return false;
    return monthcheck_raise_month(watch->out, &raise);
}

static bool rule_changed(const monthcheck_watch *watch) {
    int32_t month = watch->scope.month;
    for (uint32_t step = 0; step < MONTHCHECK_CHANGED_MONTHS; step++) {
        if (rule_changed_month(watch, month)) return true;
        month = eutime_month_first(month - 1);
        if (month < BOOKS_DAY_MIN) return false;
    }
    return false;
}

static bool run_rules(const monthcheck_watch *watch) {
    bool started = watch->first_month == 0 || watch->scope.month >= watch->first_month;
    if (started && (rule_statements(watch) || rule_fiscal(watch) || rule_unmatched(watch) || rule_month_open(watch))) {
        return true;
    }
    return rule_changed(watch);
}

bool monthcheck_inputs_of(const ev_view *view, monthcheck_inputs *inputs) {
    *inputs = (monthcheck_inputs){
        .bank = monthcheck_read_book(view), .months = monthcheck_read_months(view),
        .recon = monthcheck_read_matches(view), .fiscal = monthcheck_read_fiscal(view),
        .ledger = monthcheck_read_ledger(view), .invoices = monthcheck_read_invoices(view),
        .sales = monthcheck_read_sales(view), .venue = monthcheck_read_venue(view)};
    return inputs->bank != NULL && inputs->months != NULL && inputs->recon != NULL && inputs->fiscal != NULL &&
           inputs->ledger != NULL && inputs->invoices != NULL && inputs->sales != NULL && inputs->venue != NULL;
}

static bool bind(monthcheck_watch *watch, const ev_view *view) {
    watch->raises = monthcheck_read_raises(view);
    return monthcheck_inputs_of(view, &watch->inputs) && monthcheck_pending_room(watch->raises);
}

void monthcheck_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    monthcheck_watch watch;
    int64_t now_s = 0;
    (void)event;
    memset(&watch, 0, sizeof watch);
    if (!bind(&watch, view) || !monthcheck_now_s(head, &now_s) || now_s > (int64_t)UINT32_MAX) return;
    watch.out = out;
    watch.today = eutime_local_day(now_s, MONTHCHECK_UTC_OFFSET_S);
    if (watch.today <= 0) return;
    watch.first_month = monthcheck_first_month(&watch.inputs);
    if (!monthcheck_scope_of(&watch.inputs, eutime_month_first(eutime_month_first(watch.today) - 1), &watch.scope)) {
        return;
    }
    (void)run_rules(&watch);
}

void monthcheck_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    const monthcheck_raises *raises = monthcheck_read_raises(view);
    const monthcheck_pending *pending;
    books_raise_refused refused;
    (void)head;
    if (raises == NULL || event->origin_seq == 0u || event->origin_system != ev_view_system(view)) return;
    pending = monthcheck_pending_by_seq(raises, event->origin_seq);
    if (pending == NULL) return;
    memset(&refused, 0, sizeof refused);
    refused.kind = pending->kind;
    memcpy(refused.subject, pending->subject, BOOKS_SUBJECT_BYTES);
    (void)monthcheck_emit_raise_refused(out, &refused);
}
