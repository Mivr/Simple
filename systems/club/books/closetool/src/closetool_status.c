#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/closetool/src/closetool_internal.h"

static const char *const state_words[] = {"open", "done", "waived", "open", "not yet", "unknown", "before the books"};

static const char *const status_args[] = {"month"};

bool closetool_check(closetool_run_t *run, int32_t month) {
    return monthcheck_check(&run->ctx->inputs, month, run->today, &run->ctx->check);
}

static const monthcheck_item_t *item_of(const closetool_run_t *run, uint8_t item) {
    return &run->ctx->check.items[item - 1u];
}

static const char *missing_module(const closetool_run_t *run, uint8_t item) {
    const monthcheck_inputs_t *inputs = &run->ctx->inputs;
    bool money = item == MONTHEND_ITEM_BANK_MATCHED || item == MONTHEND_ITEM_CASH;
    if ((item == MONTHEND_ITEM_STATEMENTS || money) && inputs->bankbook == NULL) return "bankbook";
    if (money && inputs->recon == NULL) return "recon";
    if (money && inputs->ledger == NULL) return "ledger";
    if (item == MONTHEND_ITEM_INVOICES) return "invoices";
    if (inputs->fiscal == NULL) return "fiscal";
    if (inputs->sales == NULL) return "sales";
    if (inputs->shifts == NULL) return "shifts";
    return "cal";
}

static void put_state(core_buf_t *text, const closetool_run_t *run, uint8_t item, uint8_t state) {
    closetool_put(text, state < sizeof state_words / sizeof state_words[0] ? state_words[state] : "open");
    if (state == MONTHCHECK_UNKNOWN) {
        closetool_put(text, " (");
        closetool_put(text, missing_module(run, item));
        closetool_put(text, " not available)");
    }
}

static void put_confirmed_by(core_buf_t *text, const closetool_run_t *run, int32_t month, uint8_t item) {
    const monthend_mark_t *mark = monthend_mark(run->months, month, item, 0, MONTHEND_REPORT_BOTH);
    if (item < MONTHEND_ITEM_PAPER_INVOICES_SCANNED || mark == NULL || mark->action != MONTHEND_CONFIRM) return;
    closetool_put(text, " (confirmed by ");
    closetool_put_person(text, run, mark->person);
    closetool_put(text, " on ");
    closetool_put_date(text, closetool_local_day(mark->decided_utc));
    core_buf_put_char(text, ')');
}

static void put_waivers(core_buf_t *text, const closetool_run_t *run, int32_t month, uint8_t item) {
    uint32_t position;
    for (position = 0; position < run->months->n_marks && position < MONTHEND_MARKS_CAP; position++) {
        const monthend_mark_t *mark = &run->months->marks[position];
        if (mark->month_day != month || mark->item != item || mark->action != MONTHEND_WAIVE) continue;
        closetool_put(text, " Waived");
        closetool_put_waiver(text, run, mark);
    }
}

static void put_hint(core_buf_t *text, uint8_t item, int32_t month) {
    if (item == MONTHEND_ITEM_PAPER_INVOICES_SCANNED) {
        closetool_put(text, " Confirm when every paper invoice of ");
        closetool_put_month(text, month);
        closetool_put(text, " is scanned.");
    } else if (item == MONTHEND_ITEM_UNDOCUMENTED_REVIEWED) {
        closetool_put(text, " Review with pnl view real, then confirm.");
    } else if (item == MONTHEND_ITEM_PACKAGE_SENT) {
        closetool_put(text, " Build the package with the pack program, send it, then confirm.");
    }
}

static bool waiting(uint8_t state) {
    return state == MONTHCHECK_OPEN || state == MONTHCHECK_NOT_YET;
}

void closetool_put_item_line(core_buf_t *text, const closetool_run_t *run, uint8_t item) {
    const monthcheck_t *check = &run->ctx->check;
    const monthcheck_item_t *held = item_of(run, item);
    core_buf_put_u64(text, item);
    core_buf_put_char(text, ' ');
    closetool_put_str(text, monthend_item_name(item));
    closetool_put(text, ": ");
    if (item == MONTHEND_ITEM_PACKAGE_SENT && !check->closed) {
        closetool_put_line(text, "after closing.");
        return;
    }
    put_state(text, run, item, held->state);
    if (held->state == MONTHCHECK_DONE) put_confirmed_by(text, run, check->month_day, item);
    if (waiting(held->state)) {
        closetool_put(text, " (target ");
        closetool_put_date(text, held->target_day);
        core_buf_put_char(text, ')');
    }
    core_buf_put_char(text, '.');
    if (waiting(held->state)) closetool_put_gap(text, run, held);
    put_waivers(text, run, check->month_day, item);
    if (waiting(held->state)) put_hint(text, item, check->month_day);
    core_buf_put_char(text, '\n');
}

static uint32_t steps_open(const monthcheck_t *check) {
    uint32_t count = 0;
    uint8_t index;
    for (index = 0; index + 1u < MONTHEND_ITEMS; index++) {
        uint8_t state = check->items[index].state;
        if (state != MONTHCHECK_DONE && state != MONTHCHECK_WAIVED) count++;
    }
    return count;
}

static bool before_books(const monthcheck_t *check) {
    uint8_t index;
    for (index = 0; index < MONTHEND_ITEMS; index++) {
        if (check->items[index].state != MONTHCHECK_BEFORE_BOOKS) return false;
    }
    return true;
}

static void put_changed_figures(core_buf_t *text, const closetool_run_t *run, int32_t month) {
    const monthend_month_t *row = monthend_month(run->months, month);
    monthend_figures_t now;
    const char *separator = " ";
    if (!run->ctx->check.changed || row == NULL || !monthcheck_figures(&run->ctx->inputs, month, &now)) return;
    closetool_put(text, " Figures changed since:");
    if (now.cash_net_cents != row->figures.cash_net_cents) {
        closetool_put(text, separator);
        closetool_put(text, "cash net");
        separator = ", ";
    }
    if (now.invoices_euro_cents != row->figures.invoices_euro_cents) {
        closetool_put(text, separator);
        closetool_put(text, "invoices");
        separator = ", ";
    }
    if (now.receipts_cents != row->figures.receipts_cents) {
        closetool_put(text, separator);
        closetool_put(text, "receipts");
        separator = ", ";
    }
    if (now.shift_pay_cents != row->figures.shift_pay_cents) {
        closetool_put(text, separator);
        closetool_put(text, "shift pay");
    }
    core_buf_put_char(text, '.');
}

static void put_closed_line(core_buf_t *text, const closetool_run_t *run, int32_t month) {
    const monthend_month_t *row = monthend_month(run->months, month);
    if (row == NULL) return;
    closetool_put(text, "closed on ");
    closetool_put_date(text, closetool_local_day(row->closed_utc));
    core_buf_put_char(text, ' ');
    closetool_put_clock(text, row->closed_utc);
    closetool_put(text, " by ");
    closetool_put_person(text, run, row->closed_by);
    if (row->closes > 1) {
        closetool_put(text, " (closed ");
        core_buf_put_u64(text, row->closes);
        closetool_put(text, " times)");
    }
    core_buf_put_char(text, '.');
    put_changed_figures(text, run, month);
}

static void put_open_line(core_buf_t *text, const closetool_run_t *run) {
    const monthcheck_t *check = &run->ctx->check;
    if (check->ready) {
        closetool_put(text, "open, ready to close.");
        return;
    }
    closetool_put(text, "open, not ready (");
    closetool_put_count(text, steps_open(check), "step", "steps");
    closetool_put(text, " open");
    if (run->today < check->close_from_day) {
        closetool_put(text, "; closing is possible from ");
        closetool_put_date(text, check->close_from_day);
    }
    closetool_put(text, ").");
}

static bool put_first_line(core_buf_t *text, const closetool_run_t *run, int32_t month) {
    closetool_put(text, "Month ");
    closetool_put_month(text, month);
    closetool_put(text, ": ");
    if (before_books(&run->ctx->check)) {
        closetool_put(text, "before the books (the first account opened in ");
        closetool_put_month(text, monthcheck_first_month(&run->ctx->inputs));
        closetool_put_line(text, "); nothing to check.");
        return false;
    }
    if (run->ctx->check.closed) {
        put_closed_line(text, run, month);
    } else {
        put_open_line(text, run);
    }
    core_buf_put_char(text, '\n');
    return true;
}

bool closetool_status(closetool_run_t *run, const json_value_t *args, core_buf_t *text) {
    int32_t month = 0;
    uint8_t item;
    if (!closetool_args_known(args, status_args, sizeof status_args / sizeof status_args[0], text)) return false;
    if (!closetool_month_needed(run, args, false, &month, text)) return false;
    if (!closetool_check(run, month)) return closetool_fail(text, "Refused: the checklist could not be computed.");
    if (!put_first_line(text, run, month)) return true;
    for (item = MONTHEND_ITEM_STATEMENTS; item <= MONTHEND_ITEM_PACKAGE_SENT; item++) {
        closetool_put_item_line(text, run, item);
    }
    return true;
}
