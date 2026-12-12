#include <string.h>

#include "systems/outside/viva/viva_sync/src/viva_sync_part.h"

static bool may_start(const viva_sync_sync *sync, const viva_sync_clock *clock) {
    if (clock->now_utc <= 0 || viva_sync_operation_known(sync->operation)) return false;
    if (viva_sync_asked_full(sync)) return false;
    if (!viva_sync_count_over(sync, VIVA_SYNC_COUNT_SPACING, clock->step_s)) return false;
    if (!viva_sync_count_over(sync, VIVA_SYNC_COUNT_RETRY, clock->step_s)) return false;
    return sync->not_configured == 0 || viva_sync_count_over(sync, VIVA_SYNC_COUNT_CONFIG, clock->step_s);
}

static bool sales_window(const viva_sync_view *look, int64_t from, int64_t pass_started, viva_sync_plan *plan) {
    int64_t pass_to = plan->arg.pass_to_utc;
    int64_t window_end = viva_sync_plus(from, viva_sync_window_s(look->sync));
    int64_t pass_mark;
    if (window_end > pass_to) window_end = pass_to;
    plan->operation = VIVA_OP_SALES;
    plan->arg.from_utc = from;
    plan->arg.to_utc = window_end;
    if (window_end != pass_to) return true;
    plan->arg.flags |= VIVA_ARG_LAST_WINDOW;
    pass_mark = viva_sync_pass_mark(pass_to, pass_started);
    plan->arg.mark_utc = pass_mark > look->mark ? pass_mark : 0;
    return true;
}

static uint64_t primary_wallet(const outside_money_money *money) {
    const bank_wallet_balance *primary = outside_money_wallet_primary(money, VIVA_SYNC_CURRENCY_EUR);
    return primary != NULL ? primary->wallet : 0;
}

static bool account_page(const viva_sync_view *look, int64_t from, uint32_t page, viva_sync_plan *plan) {
    bool token = viva_sync_token_due(look->sync, look->clock->step_s);
    plan->operation = token ? (uint16_t)VIVA_OP_TOKEN : (uint16_t)VIVA_OP_ACCOUNT_TXNS;
    plan->arg.from_utc = from;
    plan->arg.wallet = primary_wallet(look->world->money);
    plan->arg.page = page;
    return true;
}

static bool pick_running(const viva_sync_view *look, viva_sync_plan *plan) {
    const viva_sync_sync *sync = look->sync;
    if (sync->pass_active != 0 && sync->pass_cursor_utc < sync->pass_to_utc) {
        plan->arg.pass_to_utc = sync->pass_to_utc;
        return sales_window(look, sync->pass_cursor_utc, sync->pass_started_utc, plan);
    }
    if (sync->account_active != 0 && sync->account_off == 0 && sync->account_keys != 0) {
        return account_page(look, sync->account_from_utc, sync->account_page, plan);
    }
    return false;
}

static bool list_due(const viva_sync_view *look, uint16_t operation, viva_sync_plan *plan) {
    const viva_sync_sync *sync = look->sync;
    bool wallets = operation == VIVA_OP_WALLETS;
    uint8_t wanted = wallets ? sync->wallets_wanted : sync->beneficiaries_wanted;
    uint32_t count = wallets ? VIVA_SYNC_COUNT_WALLETS : VIVA_SYNC_COUNT_BENEFICIARIES;
    if (wanted == 0 && !viva_sync_count_over(sync, count, look->clock->step_s)) return false;
    plan->operation = operation;
    return true;
}

static bool first_start(const viva_sync_view *look, viva_sync_plan *plan) {
    const viva_sync_sync *sync = look->sync;
    if (sync->pass_wanted == 0 && !viva_sync_count_over(sync, VIVA_SYNC_COUNT_PASS_IDLE, look->clock->step_s)) {
        return false;
    }
    plan->operation = VIVA_OP_SALES;
    plan->arg.flags = VIVA_ARG_FIRST_WINDOW | VIVA_ARG_LAST_WINDOW;
    return true;
}

static bool new_pass(const viva_sync_view *look, viva_sync_plan *plan) {
    bool possible = false;
    if (!viva_sync_pass_due(look, &possible) || !possible) return false;
    plan->arg.flags = VIVA_ARG_FIRST_WINDOW;
    plan->arg.pass_to_utc = viva_sync_pass_end(look);
    return sales_window(look, look->mark, look->clock->now_utc, plan);
}

static bool account_due(const viva_sync_view *look, viva_sync_plan *plan) {
    const viva_sync_sync *sync = look->sync;
    uint32_t step_s = look->clock->step_s;
    if (sync->account_keys == 0) return false;
    if (sync->account_off != 0 && !viva_sync_count_over(sync, VIVA_SYNC_COUNT_ACCOUNT_OFF, step_s)) return false;
    if (sync->account_wanted == 0 && !viva_sync_count_over(sync, VIVA_SYNC_COUNT_ACCOUNT, step_s)) return false;
    return account_page(look, viva_sync_account_start(look->world->money), 1, plan);
}

static bool pick_due(const viva_sync_view *look, viva_sync_plan *plan) {
    if (list_due(look, VIVA_OP_WALLETS, plan) || list_due(look, VIVA_OP_BENEFICIARIES, plan)) return true;
    if (look->mark <= 0 && first_start(look, plan)) return true;
    if (look->mark > 0 && new_pass(look, plan)) return true;
    return account_due(look, plan);
}

bool viva_sync_pick(const viva_sync_sync *sync, const viva_sync_world *world, const viva_sync_clock *clock,
                    viva_started *chosen) {
    viva_sync_view look = {.sync = sync, .world = world, .clock = clock};
    viva_sync_plan plan;
    if (sync == NULL || world == NULL || world->money == NULL || clock == NULL || chosen == NULL) return false;
    if (!may_start(sync, clock)) return false;
    look.mark = outside_money_card_taken_up_to(world->money);
    memset(&plan, 0, sizeof plan);
    plan.arg.now_utc = clock->now_utc;
    if (!pick_running(&look, &plan) && !pick_due(&look, &plan)) return false;
    memset(chosen, 0, sizeof *chosen);
    chosen->call = viva_sync_next_call(sync->call);
    chosen->operation = plan.operation;
    memcpy(chosen->arg, &plan.arg, sizeof chosen->arg);
    return true;
}
