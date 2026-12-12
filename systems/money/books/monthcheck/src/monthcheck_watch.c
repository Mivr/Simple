#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

enum { DUE_STATEMENTS = 2, DUE_FISCAL = 7, DUE_UNMATCHED = 8, DUE_MONTH_OPEN = 10 };

typedef struct monthcheck_watch {
    monthcheck_inputs inputs;
    const monthcheck_raises *raises;
    monthcheck_plan *plan;
    int32_t today;
    int32_t first_month;
    monthcheck_scope scope;
} monthcheck_watch;

static bool numbered_free(const monthcheck_watch *watch, uint16_t kind, uint8_t number) {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    monthcheck_numbered_subject(subject, number, watch->scope.month);
    return monthcheck_free_pair(watch->raises, kind, subject);
}

static bool month_free(const monthcheck_watch *watch, uint16_t kind, int32_t month) {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    monthcheck_month_subject(subject, month);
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
        return monthcheck_plan_numbered(watch->plan, BOOKS_NOTIFY_STATEMENT_MISSING, account, watch->scope.month);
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
        return monthcheck_plan_numbered(watch->plan, BOOKS_NOTIFY_FISCAL_MISSING, device, watch->scope.month);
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
    if (!month_free(watch, BOOKS_NOTIFY_UNMATCHED, raise.month) || !money_open(watch)) return false;
    if (!monthcheck_open_money(&watch->scope, &open)) return false;
    raise.amount_cents = monthcheck_sum(open.lines_cents, open.entries_cents);
    return monthcheck_plan_month(watch->plan, &raise);
}

static bool rule_month_open(const monthcheck_watch *watch) {
    monthcheck_month_raise raise = {.lead = "Month ", .rest = " not closed", .month = watch->scope.month,
                                    .kind = BOOKS_NOTIFY_MONTH_OPEN};
    if (watch->today < watch->scope.next_month + DUE_MONTH_OPEN) return false;
    if (!month_free(watch, BOOKS_NOTIFY_MONTH_OPEN, raise.month) || monthcheck_month_closed(&watch->scope)) {
        return false;
    }
    return monthcheck_plan_month(watch->plan, &raise);
}

static bool run_rules(const monthcheck_watch *watch) {
    if (watch->first_month != 0 && watch->scope.month < watch->first_month) return false;
    return rule_statements(watch) || rule_fiscal(watch) || rule_unmatched(watch) || rule_month_open(watch);
}

static bool inputs_complete(const monthcheck_inputs *inputs) {
    return inputs->bank != NULL && inputs->months != NULL && inputs->recon != NULL && inputs->fiscal != NULL &&
           inputs->ledger != NULL && inputs->invoices != NULL && inputs->sales != NULL && inputs->venue != NULL;
}

bool monthcheck_inputs_of(const ev_view *view, monthcheck_inputs *inputs) {
    *inputs = (monthcheck_inputs){
        .bank = monthcheck_read_book(view), .months = monthcheck_read_months(view),
        .recon = monthcheck_read_matches(view), .fiscal = monthcheck_read_fiscal(view),
        .ledger = monthcheck_read_ledger(view), .invoices = monthcheck_read_invoices(view),
        .sales = monthcheck_read_sales(view), .venue = monthcheck_read_venue(view)};
    return inputs_complete(inputs);
}

static monthcheck_scene_state now_of(int64_t time_us, int64_t *now_s) {
    *now_s = 0;
    if (time_us == INT64_MIN) return MONTHCHECK_SCENE_UNKNOWN;
    if (time_us < MONTHCHECK_MICROSECONDS) return MONTHCHECK_SCENE_NONE;
    *now_s = time_us / MONTHCHECK_MICROSECONDS;
    return *now_s <= (int64_t)UINT32_MAX ? MONTHCHECK_SCENE_OPEN : MONTHCHECK_SCENE_NONE;
}

monthcheck_scene_state monthcheck_scene_of(const monthcheck_world *world, int64_t time_us, monthcheck_scene *scene) {
    scene->world = *world;
    scene->now_s = 0;
    if (world->raises == NULL || !monthcheck_pending_room(world->raises)) return MONTHCHECK_SCENE_NONE;
    if (!inputs_complete(&world->inputs)) return MONTHCHECK_SCENE_NONE;
    return now_of(time_us, &scene->now_s);
}

bool monthcheck_next_raise(const monthcheck_scene *scene, monthcheck_plan *plan) {
    monthcheck_watch watch;
    memset(&watch, 0, sizeof watch);
    watch.inputs = scene->world.inputs;
    watch.raises = scene->world.raises;
    watch.plan = plan;
    watch.today = eutime_local_day(scene->now_s, MONTHCHECK_UTC_OFFSET_S);
    if (watch.today <= 0) return false;
    watch.first_month = monthcheck_first_month(&watch.inputs);
    if (!monthcheck_scope_of(&watch.inputs, eutime_month_first(eutime_month_first(watch.today) - 1), &watch.scope)) {
        return false;
    }
    return run_rules(&watch);
}

static bool answer_refusal(const ev_view *view, const ev_step_refused *event, books_raise_refused *refused) {
    const monthcheck_raises *raises = monthcheck_read_raises(view);
    const monthcheck_pending *pending;
    if (raises == NULL || event->origin_seq == 0u || event->origin_system != ev_view_system(view)) return false;
    pending = monthcheck_pending_by_seq(raises, event->origin_seq);
    if (pending == NULL) return false;
    memset(refused, 0, sizeof *refused);
    refused->kind = pending->kind;
    memcpy(refused->subject, pending->subject, BOOKS_SUBJECT_BYTES);
    return true;
}

void monthcheck_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    books_raise_refused refused;
    monthcheck_raises *after;
    if (!answer_refusal(view, event, &refused)) return;
    (void)monthcheck_emit_raise_refused(out, &refused);
    after = monthcheck_book_after(out, monthcheck_read_raises(view));
    if (after != NULL) monthcheck_raises_on_raise_refused(after, head, &refused);
    monthcheck_post_step(view, head, after, out);
}
