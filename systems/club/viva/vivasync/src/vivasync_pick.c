#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/viva/vivasync/src/vivasync_internal.h"

typedef struct {
    const viva_slice_t *sync;
    const cardpay_slice_t *cardpay;
    const wallet_slice_t *wallet;
    const cal_slice_t *cal;
    int64_t now;
    int64_t mark;
} viva_view_t;

int64_t viva_window_s(const viva_slice_t *sync) {
    return sync->window_s != 0 ? (int64_t)sync->window_s : (int64_t)VIVA_WINDOW_MAX_S;
}

static int64_t earlier(int64_t first, int64_t second) {
    return first < second ? first : second;
}

static bool may_start(const viva_slice_t *sync, int64_t now) {
    if (now <= 0 || sync->op != VIVA_OP_NONE) return false;
    if (now >= sync->started_utc - VIVA_CLOCK_BACK_S && now < sync->started_utc + VIVA_SPACING_S) return false;
    if (now < sync->retry_at_utc) return false;
    return !(sync->not_configured != 0 && now < sync->config_retry_utc);
}

static bool sales_window(const viva_view_t *view, int64_t from, int64_t pass_to, int64_t pass_started,
                         viva_started_t *pick) {
    int64_t window_end = earlier(from + viva_window_s(view->sync), pass_to);
    int64_t pass_mark;
    pick->op = VIVA_OP_SALES;
    pick->arg.from_utc = from;
    pick->arg.to_utc = window_end;
    pick->arg.pass_to_utc = pass_to;
    if (window_end != pass_to) return true;
    pick->arg.flags |= VIVA_ARG_LAST_WINDOW;
    pass_mark = viva_pass_mark(pass_to, pass_started);
    pick->arg.mark_utc = pass_mark > view->mark ? pass_mark : 0;
    return true;
}

static uint64_t primary_wallet(const wallet_slice_t *wallet) {
    const wallet_balance_t *primary;
    if (wallet == NULL) return 0;
    primary = wallet_primary(wallet, VIVA_CURRENCY_EUR);
    return primary != NULL ? primary->wallet : 0;
}

static int64_t account_start(const wallet_slice_t *wallet) {
    int64_t newest;
    if (wallet == NULL) return 0;
    newest = wallet_newest_txn_utc(wallet);
    return newest > VIVA_ACCOUNT_OVERLAP_S ? newest - VIVA_ACCOUNT_OVERLAP_S : 0;
}

static bool account_page(const viva_view_t *view, int64_t from, uint32_t page, viva_started_t *pick) {
    pick->op = VIVA_OP_ACCOUNT_TXNS;
    pick->arg.from_utc = from;
    pick->arg.wallet = primary_wallet(view->wallet);
    pick->arg.page = page;
    return true;
}

static bool only(uint16_t operation, viva_started_t *pick) {
    pick->op = operation;
    return true;
}

static bool pick_running(const viva_view_t *view, viva_started_t *pick) {
    const viva_slice_t *sync = view->sync;
    if (sync->pass_active != 0 && sync->pass_cursor_utc < sync->pass_to_utc) {
        return sales_window(view, sync->pass_cursor_utc, sync->pass_to_utc, sync->pass_started_utc, pick);
    }
    if (sync->account_active != 0 && sync->account_off == 0) {
        return account_page(view, sync->account_from_utc, sync->account_page, pick);
    }
    return false;
}

static bool lists_due(const viva_view_t *view, viva_started_t *pick) {
    const viva_slice_t *sync = view->sync;
    if (sync->wallets_wanted != 0 || view->now >= sync->wallets_done_utc + VIVA_WALLETS_S) {
        return only(VIVA_OP_WALLETS, pick);
    }
    if (sync->beneficiaries_wanted != 0 || view->now >= sync->beneficiaries_done_utc + VIVA_BENEFICIARIES_S) {
        return only(VIVA_OP_BENEFICIARIES, pick);
    }
    return false;
}

static bool first_start(const viva_view_t *view, viva_started_t *pick) {
    const viva_slice_t *sync = view->sync;
    if (sync->pass_wanted == 0 && view->now < sync->pass_started_utc + VIVA_IDLE_S) return false;
    pick->op = VIVA_OP_SALES;
    pick->arg.flags = VIVA_ARG_FIRST_WINDOW | VIVA_ARG_LAST_WINDOW;
    return true;
}

static int64_t pass_period(const viva_view_t *view) {
    return viva_running(view->sync, view->cardpay, view->cal, view->now) ? VIVA_RUNNING_S : VIVA_IDLE_S;
}

static bool pass_due(const viva_view_t *view, int32_t cursor_night) {
    const viva_slice_t *sync = view->sync;
    int64_t settled_at = eutime_night_start_utc(cursor_night + 1, CLUB_UTC_OFFSET_S) + VIVA_SETTLE_S;
    if (sync->pass_wanted != 0 || settled_at <= view->now) return true;
    return view->now >= sync->pass_started_utc + pass_period(view);
}

static bool new_pass(const viva_view_t *view, viva_started_t *pick) {
    int32_t cursor_night = eutime_night(view->mark, CLUB_UTC_OFFSET_S);
    int64_t pass_to;
    if (!pass_due(view, cursor_night)) return false;
    pass_to = earlier(view->now, eutime_night_start_utc(cursor_night + VIVA_PASS_NIGHTS_MAX, CLUB_UTC_OFFSET_S));
    if (pass_to <= view->mark) return false;
    pick->arg.flags = VIVA_ARG_FIRST_WINDOW;
    return sales_window(view, view->mark, pass_to, view->now, pick);
}

static bool account_due(const viva_view_t *view, viva_started_t *pick) {
    const viva_slice_t *sync = view->sync;
    if (sync->account_off != 0 && view->now < sync->account_off_until_utc) return false;
    if (sync->account_wanted == 0 && view->now < sync->account_done_utc + VIVA_ACCOUNT_S) return false;
    return account_page(view, account_start(view->wallet), 1, pick);
}

static bool pick_due(const viva_view_t *view, viva_started_t *pick) {
    if (lists_due(view, pick)) return true;
    if (view->mark <= 0 && first_start(view, pick)) return true;
    if (view->mark > 0 && new_pass(view, pick)) return true;
    return account_due(view, pick);
}

bool viva_pick(const viva_slice_t *sync, const cardpay_slice_t *cardpay, const wallet_slice_t *wallet,
               const cal_slice_t *cal, int64_t now_utc, viva_started_t *out) {
    viva_view_t view = {sync, cardpay, wallet, cal, now_utc, 0};
    viva_started_t pick;
    if (sync == NULL || cardpay == NULL || out == NULL || !may_start(sync, now_utc)) return false;
    view.mark = cardpay_taken_up_to(cardpay);
    memset(&pick, 0, sizeof pick);
    pick.call = sync->call + 1u;
    pick.arg.now_utc = now_utc;
    if (!pick_running(&view, &pick) && !pick_due(&view, &pick)) return false;
    *out = pick;
    return true;
}
